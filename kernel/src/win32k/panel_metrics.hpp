#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include "panel_mode.hpp"

namespace pn::win32k {

struct Panel {
    std::uint32_t width_mm = 0, height_mm = 0;
    std::uint32_t scale = 100;           // percent
    std::uint32_t dpi[2] = {};           // the glass', across and down
    std::uint32_t angular_dpi[2] = {};   // at which a pixel of 96 DPI looks as at 28 inches
};

namespace panel_detail {
using u32 = std::uint32_t;
constexpr double kDiagonal = 5.2 * 25.4;  // mm
// Native tablet profile models a larger physical display, not stock phone size.
constexpr double kTabletDiagonal = 8.0 * 25.4;  // mm
constexpr u32 kDistance = 180;            // tenths of an inch from the eye, for any screen below 9 inches
constexpr u32 kSmallest[2] = {320, 480};  // what must be left of the screen's pixels after scaling

// The scales of Windows 10 Mobile, and how far each goes: 100 below 120 percent, 125 below 139 ...
constexpr u32 kScales[12] = {100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500};
constexpr u32 kLimits[11] = {120, 139, 163, 178, 213, 232, 275, 325, 375, 425, 450};

struct Details : Panel {
    u32 wanted[2] = {};   // the angular DPI in percent of 96
    u32 step = 0, last = 0;  // of kScales: the one taken, and the largest the screen has room for
};

inline bool tablet_geometry(PanelMode mode) {
    return mode.width == 1968 && mode.height == 2184;
}

// Independently backed desktop output, modeled at 144 DPI.
inline Details external_metrics(PanelMode mode) {
    Details d{};
    d.scale = 150; d.step = 2; d.last = 2;
    d.width_mm = (mode.width * 254u + 720u) / 1440u;
    d.height_mm = (mode.height * 254u + 720u) / 1440u;
    d.dpi[0] = d.dpi[1] = 144;
    d.angular_dpi[0] = d.angular_dpi[1] = 144;
    d.wanted[0] = d.wanted[1] = 150;
    return d;
}

inline Details measure(PanelMode mode, bool tablet_profile = false) {
    const u32 px[2] = {mode.width, mode.height};
    Details d;
    const double diagonal = tablet_profile && tablet_geometry(mode) ? kTabletDiagonal : kDiagonal;
    const double mm = diagonal / std::hypot(px[0], px[1]);
    u32 size[2];
    for (int i : {0, 1}) {
        size[i] = std::max(1u, static_cast<u32>(std::lround(px[i] * mm)));
        d.dpi[i] = px[i] * 254 / (size[i] * 10);
        d.wanted[i] = d.dpi[i] * kDistance * 100 / (280 * 96);
        d.angular_dpi[i] = d.wanted[i] * 96 / 100;
    }
    d.width_mm = size[0];
    d.height_mm = size[1];
    const u32 lesser = std::min(px[0], px[1]), greater = std::max(px[0], px[1]);
    for (u32 i = 1; i < std::size(kScales); ++i)
        if (lesser * 100 / kScales[i] >= kSmallest[0] && greater * 100 / kScales[i] >= kSmallest[1]) d.last = i;
    while (d.step < d.last && (d.wanted[0] + d.wanted[1]) / 2 >= kLimits[d.step]) ++d.step;
    d.scale = kScales[d.step];
    return d;
}

// Return the public monitor DPI query for the selected panel, preserving the
// mobile awareness behavior. Type 0 is effective, 1 angular, 2 physical.
inline std::array<u32, 2> monitor_dpi_values(const Panel& p, u32 type, bool aware) {
    std::array<u32, 2> dpi{};
    for (unsigned i = 0; i < dpi.size(); ++i) {
        dpi[i] = type == 0 ? 96 * p.scale / 100 : type == 1 ? p.angular_dpi[i] : p.dpi[i];
        if (!aware) dpi[i] = dpi[i] * 100 / p.scale;
    }
    return dpi;
}

// Key by both pixel dimensions. The same process may see several modes.
inline Details metrics(PanelMode mode, bool tablet_profile = false) {
    static thread_local PanelMode last{};
    static thread_local bool last_tablet = false;
    static thread_local Details cached;
    if (last.width != mode.width || last.height != mode.height || last_tablet != tablet_profile) {
        cached = measure(mode, tablet_profile);
        last = mode;
        last_tablet = tablet_profile;
    }
    return cached;
}
}  // namespace panel_detail
}  // namespace pn::win32k
