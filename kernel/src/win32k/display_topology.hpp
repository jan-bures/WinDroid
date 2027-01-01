#pragma once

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
