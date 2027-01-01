// The one display: the device's own panel, as the size of a real one gives its scale (panel.cpp).
#pragma once
#include "../nt.hpp"
#include "panel_metrics.hpp"
#include "display_topology.hpp"

namespace pn::win32k {

bool scale_range_enabled();
bool scale_trial_active();
bool tablet_density_active();
Panel panel();
DisplayTopology current_display_topology();

// The names of the monitor behind it, the same wherever they are asked for (nt/pnp.cpp lists the interface).
constexpr char16_t kMonitorId[] = u"DISPLAY\\Default_Monitor\\1&0&0&UID0";
constexpr char16_t kMonitorInterface[] = u"\\\\?\\DISPLAY#Default_Monitor#1&0&0&UID0#{e6f07b5f-ee97-4a90-b076-33f57bf4eaa7}";
constexpr char16_t kExternalMonitorInterface[] = u"\\\\?\\DISPLAY#Default_Monitor#1&0&0&UID1#{e6f07b5f-ee97-4a90-b076-33f57bf4eaa7}";

}  // namespace pn::win32k
