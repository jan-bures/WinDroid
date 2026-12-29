#pragma once

#include <array>
#include <cstdint>

namespace pn::win32k {

// PocketNT exposes one virtual panel mode, at 60 Hz. Keep the source,
// target and D3DKMT enumeration dimensions derived from one snapshot.
struct PanelMode {
    std::uint32_t width, height;

    constexpr std::uint64_t pixel_rate() const {
        return std::uint64_t(width) * height * 60;
    }
    // DISPLAYCONFIG_VIDEO_SIGNAL_INFO after the pixel-rate field.
    constexpr std::array<std::uint32_t, 10> signal() const {
        return {height * 60, 1, 60, 1, width, height, width, height,
                255 /* other standard */, 1 /* progressive */};
    }
    // D3DKMT_DISPLAYMODE, 44 bytes. Keep all flags (including stereo) defined.
    constexpr std::array<std::uint32_t, 11> enumeration() const {
        return {width, height, 21 /* A8R8G8B8 */, 60, 60, 1, 1 /* progressive */,
                1 /* identity rotation */, 0, 1 /* validated against monitor */, 0};
    }
};

// Read both live screen dimensions under the user lock, not the boot config.
PanelMode current_panel_mode();

} // namespace pn::win32k
