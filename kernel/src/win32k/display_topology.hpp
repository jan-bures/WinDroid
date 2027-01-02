#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include "panel_mode.hpp"

namespace pn::win32k {

// D3DDDI_ALLOCATIONINFO declares a VidPN source only for primary allocations.
inline constexpr std::uint32_t kNoPresentSource = 0xffffffffu;
constexpr std::uint32_t declared_present_source(std::uint32_t flags, std::uint32_t id) {
    return flags & 1 ? id : kNoPresentSource;
}

// The shared monitor record is eligible for native monitor selection only when active.
// This is not the public MONITORINFOF_PRIMARY flag; primary identity is separate.
constexpr std::uint32_t shared_monitor_flags(std::uint32_t flags, bool active) {
    return active ? flags | 1u : flags & ~1u;
}

// The Mobile 15254 per-monitor-aware GetMonitorInfoW reads its raw work
// rectangle at 0x4c, separately from the raw bounds at 0x1c. Keep the
// established single-output layout until the isolated dock trial is prepared.
constexpr std::uint32_t shared_work_rect_offset(bool mobile_dock_prepared) {
    return mobile_dock_prepared ? 0x4cu : 0x2cu;
}

// Native 15254 reads three coordinate-awareness rectangles from both MONITOR
// and DISPLAYINFO. PocketNT intentionally keeps all Win32 coordinates in the
// same pixel space; UIX and projection apply their own DPI scale. Therefore
// mirror the actual rectangles, rather than leaving an alternative empty or
// storing the obsolete DPI pair at the system-aware monitor rectangle.
inline constexpr std::array<std::uint32_t, 3> kSharedMonitorBounds{0x1c, 0x2c, 0x3c};
inline constexpr std::array<std::uint32_t, 3> kSharedMonitorWork{0x4c, 0x5c, 0x6c};
inline constexpr std::array<std::uint32_t, 3> kSharedVirtualBounds{0x18, 0x28, 0x38};

// The ordinary Win32 monitor-name contract uses a 32-WCHAR GDI name.
// Resolve from the already-validated monitor source, not a global primary name.
constexpr std::optional<std::array<char16_t, 32>> monitor_gdi_name(int source) {
    if (source < 0 || source > 1) return std::nullopt;
    constexpr char16_t primary[] = u"\\\\.\\DISPLAY1", external[] = u"\\\\.\\DISPLAY2";
    static_assert(sizeof primary == sizeof external);
    std::array<char16_t, 32> name{};
    const auto* text = source ? external : primary;
    for (unsigned i = 0; i < sizeof primary / sizeof(char16_t); ++i) name[i] = text[i];
    return name;
}

// A source and target describe the same independently presented output.
// This is a geometry/serialization model, not an output registration API.
// Never publish a second path until its real scanout, monitor and input
// routing have been installed together.
struct DisplayOutput {
    std::uint32_t source_id, target_id, technology;
    std::int32_t left, top;
    PanelMode mode;
    constexpr std::array<std::int32_t, 4> rectangle() const {
        return {left, top, left + static_cast<std::int32_t>(mode.width),
                top + static_cast<std::int32_t>(mode.height)};
    }
    constexpr bool has_valid_mode() const {
        return mode.width && mode.height && mode.width <= 3840 && mode.height <= 3840;
    }
};

struct DisplayTopology {
    static constexpr std::uint32_t internal_technology = 0x80000000;
    static constexpr std::uint32_t hdmi_technology = 5;
    std::array<DisplayOutput, 2> outputs{};
    std::uint32_t count = 0;

    static constexpr DisplayTopology internal(PanelMode mode) {
        return {{{{0, 0, internal_technology, 0, 0, mode}, {}}}, 1};
    }

    // Only the owner of the actual display backing may select this topology.
    // The test fixture exercises distinct outputs; runtime remains internal
    // until the external scanout and device enumeration are implemented.
    constexpr std::optional<DisplayTopology> extended(PanelMode external) const {
        if (count != 1 || !outputs[0].has_valid_mode()) return std::nullopt;
        auto next = *this;
        next.outputs[1] = {1, 1, hdmi_technology,
                           static_cast<std::int32_t>(outputs[0].mode.width), 0, external};
        if (!next.outputs[1].has_valid_mode()) return std::nullopt;
        next.count = 2;
        return next;
    }

    // All coordinates are guest desktop pixels, not Android viewport pixels.
    constexpr std::array<std::int32_t, 4> bounds() const {
        auto r = outputs[0].rectangle();
        for (unsigned i = 1; i < count; ++i) {
            const auto o = outputs[i].rectangle();
            r = {std::min(r[0], o[0]), std::min(r[1], o[1]),
                 std::max(r[2], o[2]), std::max(r[3], o[3])};
        }
        return r;
    }

    // Largest overlap, or nearest monitor if the window is entirely outside
    // both screens. Ties are settled by the primary, as in single mode.
    constexpr unsigned source_for_rect(std::array<std::int32_t, 4> r) const {
        using I = std::int64_t;
        unsigned best = 0;
        std::uint64_t best_area = 0;
        I best_distance = INT64_MAX;
        const I x = (I(r[0]) + r[2]) / 2, y = (I(r[1]) + r[3]) / 2;
        for (unsigned i = 0; i < count; ++i) {
            const auto o = outputs[i].rectangle();
            const auto w = std::max(I(0), I(std::min(r[2], o[2])) - std::max(r[0], o[0]));
            const auto h = std::max(I(0), I(std::min(r[3], o[3])) - std::max(r[1], o[1]));
            const auto area = std::uint64_t(w) * std::uint64_t(h);
            const auto distance = std::max({I(0), I(o[0]) - x, x - I(o[2]) + 1}) +
                                  std::max({I(0), I(o[1]) - y, y - I(o[3]) + 1});
            if (area > best_area || (!area && !best_area && distance < best_distance)) {
                best = i; best_area = area; best_distance = distance;
            }
        }
        return best;
    }

    constexpr std::optional<std::array<std::int32_t, 2>> local_to_desktop(unsigned source, int x, int y) const {
        if (source >= count || x < 0 || y < 0) return std::nullopt;
        const auto& d = outputs[source];
        if (std::uint32_t(x) >= d.mode.width || std::uint32_t(y) >= d.mode.height) return std::nullopt;
        return std::array<std::int32_t, 2>{d.left + x, d.top + y};
    }

    constexpr std::uint32_t mode_count() const { return count * 2; }
    constexpr std::uint32_t topology_id() const { return count == 2 ? 4u : 1u; }
    constexpr std::array<std::uint32_t, 18> path(unsigned index,
                                              std::uint32_t luid, std::uint32_t high) const {
        const auto& d = outputs[index];
        return {luid, high, d.source_id, index * 2, 1,
                luid, high, d.target_id, index * 2 + 1, d.technology,
                1, 1, 60, 1, 1, 1, 1, 1};
    }
    constexpr std::array<std::uint32_t, 16> source(unsigned index,
                                                std::uint32_t luid, std::uint32_t high) const {
        const auto& d = outputs[index];
        return {1, d.source_id, luid, high, d.mode.width, d.mode.height, 4,
                static_cast<std::uint32_t>(d.left), static_cast<std::uint32_t>(d.top)};
    }
    constexpr std::array<std::uint32_t, 16> target(unsigned index,
                                                std::uint32_t luid, std::uint32_t high) const {
        const auto& d = outputs[index];
        const auto rate = d.mode.pixel_rate();
        const auto signal = d.mode.signal();
        std::array<std::uint32_t, 16> packet{2, d.target_id, luid, high,
            static_cast<std::uint32_t>(rate), static_cast<std::uint32_t>(rate >> 32)};
        for (unsigned i = 0; i < signal.size(); ++i) packet[6 + i] = signal[i];
        return packet;
    }
};

} // namespace pn::win32k
