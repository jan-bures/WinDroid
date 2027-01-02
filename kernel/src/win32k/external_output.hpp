#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include "display_topology.hpp"

namespace pn::win32k {

// External topology may be advertised only after every actual subsystem owns
// its backing. A descriptor or prepared memory plane alone is not a display.
struct ExternalFacilities {
    enum Facility : std::uint32_t {
        Frame = 1, Monitor = 2, Pnp = 4, Terminal = 8,
        Graphics = 16, Host = 32, Input = 64
    };
    static constexpr std::uint32_t all = Frame | Monitor | Pnp | Terminal | Graphics | Host | Input;
    PanelMode mode{};
    std::uint32_t installed = 0;
    bool published = false;
    bool cold_pending = false;
    constexpr bool prepared() const { return (installed & Frame) != 0; }
    constexpr bool backed() const { return installed == all; }
    constexpr bool ready() const { return backed() && published; }
    constexpr bool prepare(PanelMode candidate, bool deferred = false) {
        if (installed || !candidate.width || !candidate.height ||
            candidate.width > 3840 || candidate.height > 3840) return false;
        mode = candidate;
        installed = Frame;
        published = !deferred;
        return true;
    }
    constexpr bool attach() {
        if (!backed() || published) return false;
        published = true;
        return true;
    }
    // The genuine renderer negotiated before guest services start. A cold
    // experiment can be armed only when every other facility is already real;
    // the first actual shared monitor initialization completes publication.
    constexpr bool arm_cold(bool requested, bool negotiated, bool before_services) {
        if (!requested || !negotiated || !before_services || published || cold_pending ||
            !prepared() || (installed | Monitor) != all) return false;
        cold_pending = true;
        return true;
    }
    constexpr bool complete_cold() {
        if (!cold_pending || !backed()) return false;
        cold_pending = false;
        return attach();
    }
    constexpr bool mark(Facility f) {
        if (!prepared() || f == Frame || !(all & f) || (f & (f - 1))) return false;
        installed |= f;
        return true;
    }
    constexpr DisplayTopology topology(PanelMode internal) const {
        auto primary = DisplayTopology::internal(internal);
        if (!ready()) return primary;
        auto pair = primary.extended(mode);
        return pair ? *pair : primary;
    }
    constexpr std::size_t pixel_bytes() const {
        return prepared() ? std::size_t(mode.width) * mode.height * 4 : 0;
    }
};

// Copy only an independently backed output, preserving the existing frame
// outside the requested dirty rectangle. Caller publishes after a successful
// validated copy. Exact source/destination capacity is checked before writes.
struct PlaneRect { int left, top, right, bottom; };
inline bool copy_output_rect(std::uint32_t* to, std::size_t to_bytes,
                             const std::uint32_t* from, std::size_t from_bytes,
                             unsigned pitch, PanelMode mode, PlaneRect r, bool rgba) {
    if (!to || !from || !mode.width || !mode.height || mode.width > 3840 || mode.height > 3840 ||
        pitch % 4 || pitch < 4ull * mode.width ||
        from_bytes < std::uint64_t(mode.height - 1) * pitch + 4ull * mode.width ||
        to_bytes < std::uint64_t(mode.width) * mode.height * 4) return false;
    r.left = std::max(r.left, 0); r.top = std::max(r.top, 0);
    r.right = std::min(r.right, static_cast<int>(mode.width));
    r.bottom = std::min(r.bottom, static_cast<int>(mode.height));
    if (r.left >= r.right || r.top >= r.bottom) return false;
    for (int y = r.top; y < r.bottom; ++y) {
        const auto* in = from + std::size_t(y) * (pitch / 4);
        auto* out = to + std::size_t(y) * mode.width;
        if (!rgba) std::copy(in + r.left, in + r.right, out + r.left);
        else for (int x = r.left; x < r.right; ++x)
            out[x] = (in[x] & 0xFF00FF00u) | ((in[x] >> 16) & 0xFFu) | ((in[x] & 0xFFu) << 16);
    }
    return true;
}
// Opt-in diagnostic only: a boolean indicating whether a validated region has
// any nonblack RGB. Never expose colors, pixels, checksums, or image content.
inline bool plane_has_rgb(const std::uint32_t* pixels, std::size_t capacity,
                          unsigned pitch, PanelMode mode, PlaneRect r) {
    if (!pixels || !mode.width || !mode.height || mode.width > 3840 || mode.height > 3840 ||
        pitch % 4 || pitch < 4ull * mode.width ||
        capacity < std::uint64_t(mode.height - 1) * pitch + 4ull * mode.width) return false;
    r.left = std::max(r.left, 0); r.top = std::max(r.top, 0);
    r.right = std::min(r.right, static_cast<int>(mode.width));
    r.bottom = std::min(r.bottom, static_cast<int>(mode.height));
    for (int y = r.top; y < r.bottom; ++y) {
        const auto* row = pixels + std::size_t(y) * (pitch / 4);
        for (int x = r.left; x < r.right; ++x)
            if (row[x] & 0x00FFFFFFu) return true;
    }
    return false;
}
} // namespace pn::win32k
