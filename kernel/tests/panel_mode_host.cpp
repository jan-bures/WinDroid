#include "../src/win32k/panel_mode.hpp"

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
int main() { return 0; }
