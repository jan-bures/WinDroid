#pragma once

namespace pn::win32k {

// Lab monitor-only control: documented phone Continuum external displays
// did not support direct pen/touch. Keep primary input and independent
// monitor backing intact; retain the touch implementation for later work.
inline constexpr bool kExternalTouchTrialEnabled = false;
constexpr bool terminal_device_visible(unsigned id, bool attached,
                                       bool touch_enabled = kExternalTouchTrialEnabled) {
    return id == 1 || id == 2 || (attached && (id == 3 || (id == 4 && touch_enabled)));
}

} // namespace pn::win32k
