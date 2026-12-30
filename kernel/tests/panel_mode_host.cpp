#include "../src/win32k/panel_metrics.hpp"
#include <cassert>

using pn::win32k::PanelMode;

static constexpr bool consistent(PanelMode mode) {
    const auto e = mode.enumeration();
    const auto s = mode.signal();
    return e.size() == 11 && e[0] == mode.width && e[1] == mode.height &&
           e[2] == 21 && e[3] == 60 && e[4] == 60 && e[5] == 1 &&
           e[6] == 1 && e[7] == 1 && e[8] == 0 && e[9] == 1 && e[10] == 0 &&
           s.size() == 10 && s[0] == mode.height * 60 &&
           s[1] == 1 && s[2] == 60 && s[3] == 1 &&
           s[4] == mode.width && s[5] == mode.height &&
           s[6] == mode.width && s[7] == mode.height && s[8] == 255 && s[9] == 1 &&
           mode.pixel_rate() == std::uint64_t(mode.width) * mode.height * 60;
}

// Default boot mode, cover geometry, inner geometry, and a return to default.
// Synthetic coordinates only: no guest boot or UIX resource success is implied.
static_assert(consistent({1440, 2560}));
static_assert(consistent({1080, 2520}));
static_assert(consistent({1968, 2184}));
static_assert(consistent({2560, 1440}));
static_assert(consistent({1440, 2560}));
static_assert(PanelMode{1440, 2560}.pixel_rate() == 221184000);
int main() {
    using pn::win32k::panel_detail::metrics;
    const auto initial = metrics({1440, 2560});
    assert(initial.scale == 400 && initial.width_mm == 65 && initial.height_mm == 115);
    const auto cover = metrics({1080, 2520});
    assert(cover.scale == 300 && cover.width_mm == 52 && cover.height_mm == 121);
    const auto inner = metrics({1968, 2184});
    assert(inner.scale == 400 && inner.width_mm == 88 && inner.height_mm == 98);
    const auto rotated = metrics({2184, 1968});
    assert(rotated.width_mm == inner.height_mm && rotated.dpi[1] == inner.dpi[0]);
    const auto back = metrics({1080, 2520});
    assert(back.scale == cover.scale && back.dpi[0] == cover.dpi[0] && back.dpi[1] == cover.dpi[1]);
}
