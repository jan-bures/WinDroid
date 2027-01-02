// The panel of the phone: its size, and the scale Windows gives a display of that size.
//
// Windows takes the size from the driver (or the EDID) and works out the scale from it: how large a pixel looks at the
// distance such a screen is held at. The shell and all apps lay themselves out by that scale, so the size is one of a
// real phone, not of the window the app has: 5.2 inches across, as the Lumia 950 with the same 1440x2560, gives the 400
// percent that phone had. The image itself states neither a size nor a scale.
#include "panel.hpp"
#include "scale_query.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>

#include "../boot.hpp"
#include "../boot_panel.hpp"
#include "../display_probe.hpp"
#include "../syscall.hpp"
#include "internal.hpp"
#include "window.hpp"

namespace pn::win32k {

bool scale_range_enabled() {
    static const bool enabled = display_probe_enabled() && std::getenv("POCKETNT_READ_SCALE_RANGE");
    return enabled;
}
bool scale_trial_active() {
    static const bool trial = [] {
        const char* value = std::getenv("POCKETNT_TRIAL_STEP");
        return scale_range_enabled() && value && std::strcmp(value, "-1") == 0;
    }();
    return trial;
}
bool tablet_density_active() {
    return boot_panel::tablet_start(g_config.build, g_config.screen_w, g_config.screen_h);
}
Panel panel() { return panel_detail::effective(current_panel_mode(), scale_trial_active(), tablet_density_active()); }
DisplayTopology current_display_topology() {
    UserGuard guard;
    if (display().external.facilities.prepared()) the_monitor();
    return display().external.facilities.topology(current_panel_mode());
}

// NtGdiGetCurrentDpiInfo(monitor, info*): an NTSTATUS
NTSYS(NtGdiGetCurrentDpiInfo) {
    struct Info {
        u32 unscaled[2];       // 100, 100
        u32 scale, suggested;  // the one in use, and the one worked out from the size
        u32 pad[2];
        u32 mm[2], pixels[2];
        u32 dpi[2], preferred_dpi[2];  // the second differs once the user says how much should fit on the screen
        u32 wanted[2], distance;
        u32 unknown[3];
        i32 smallest, step, largest;  // the scales to choose from, counted from the one suggested
        u32 flags;
    };
    static_assert(sizeof(Info) == 0x60);
    // Others: 1 shown twice, 2 at least twice the pixels the panel has, 8 no monitor, 0x40 no size, 0x80 turned by 90 degrees
    constexpr u32 kInternal = 4, kPrimary = 0x20;
    UserGuard guard;
    const int source = monitor_source(c.arg(0));
    if (display().external.facilities.ready()) {
        const unsigned expected = source < 0 ? 2u : unsigned(source);
        const bool ok = source >= 0 && c.arg(1);
        PN_DISPLAY_SAMPLE(24, "extidentity %u %u %u %u", 5u, expected, ok ? expected : 2u, unsigned(ok));
    }
    if (source < 0) {
        if (display().external.facilities.ready() && display_probe_enabled())
            PN_DISPLAY_SAMPLE(8, "extviewmetric %u %u %u %u", 1u, display_view_thread_slot(), 2u, 0u);
        set_last_error(c, 1461);  // ERROR_INVALID_MONITOR_HANDLE
        return st::INVALID_HANDLE;
    }
    if (!c.arg(1)) return st::ACCESS_VIOLATION;
    const auto mode = source == 0 ? current_panel_mode() : display().external.facilities.mode;
    const auto d = source == 0 ? panel_detail::effective(mode, scale_trial_active(), tablet_density_active())
                               : panel_detail::external_metrics(mode);
    Info i{};
    i.unscaled[0] = i.unscaled[1] = 100;
    i.scale = d.scale;
    i.suggested = panel_detail::kScales[d.step];
    i.mm[0] = d.width_mm;
    i.mm[1] = d.height_mm;
    i.pixels[0] = mode.width;
    i.pixels[1] = mode.height;
    std::memcpy(i.dpi, d.dpi, sizeof i.dpi);
    std::memcpy(i.preferred_dpi, d.dpi, sizeof i.dpi);
    std::memcpy(i.wanted, d.wanted, sizeof i.wanted);
    i.distance = source == 0 ? panel_detail::kDistance : 280;
    const auto range = panel_detail::offsets(d);
    i.smallest = range.minimum;
    i.step = range.current;
    i.largest = range.maximum;
    i.flags = source == 0 ? kInternal | kPrimary : 0;
    std::memcpy(gp<void>(c.arg(1)), &i, sizeof i);
    PN_DISPLAY_SAMPLE(8, "panel %u %u %u %u", mode.width, mode.height, i.scale, i.suggested);
    if (display_probe_enabled() && display().external.facilities.ready()) {
        if (source == 1) PN_DISPLAY_SAMPLE(16, "extviewmetric %u %u %u %u", 1u, display_view_thread_slot(), 1u, i.scale);
        else PN_DISPLAY_SAMPLE(16, "extviewmetric %u %u %u %u", 1u, display_view_thread_slot(), 0u, i.scale);
    }
    return st::SUCCESS;
}

}  // namespace pn::win32k
