#include "../src/win32k/panel_metrics.hpp"
#include "../src/win32k/scale_query.hpp"
#include <cassert>
#include <cstring>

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
static void scale_query() {
    using namespace pn::win32k::panel_detail;
    constexpr PanelMode startup{1440, 2560};
    const SourceScaleQuery request{-3, 32, 0x9A5E, 0, 0, {55, 66, 77}};
    auto q = request;
    assert(read_source_scale(q, true, 0x9A5E, 0, startup) == ScaleRead::Ok);
    // Preserve the 20-byte caller header. Signed steps, not DPI or percentages.
    assert(std::memcmp(&q, &request, 20) == 0);
    assert(q.result.minimum == -9 && q.result.current == 0 && q.result.maximum == 1);
    assert(kScales[-q.result.minimum + q.result.current] == 400);
    assert(kScales[-q.result.minimum + q.result.maximum] == 450);
    assert(read_source_scale(q, true, 0x9A5E, 0, {1080, 2520}) == ScaleRead::Ok);
    assert(q.result.minimum == -7 && q.result.maximum == 0);
    assert(read_source_scale(q, true, 0x9A5E, 0, startup) == ScaleRead::Ok && q.result.minimum == -9);
    auto reject = [](SourceScaleQuery packet, bool enabled, PanelMode mode, ScaleRead expected) {
        const auto before = packet;
        assert(read_source_scale(packet, enabled, 0x9A5E, 0, mode) == expected);
        assert(std::memcmp(&packet, &before, sizeof packet) == 0);
    };
    reject(request, false, startup, ScaleRead::Disabled);
    reject(request, true, {0, 0}, ScaleRead::NoPanel);
    for (unsigned n : {20u, 31u, 33u, 4096u}) {
        q = request;
        q.size = n;
        reject(q, true, startup, ScaleRead::WrongSize);
    }
    q = request;
    q.type = -4;
    reject(q, true, startup, ScaleRead::WrongSize);
    q = request;
    q.source = 1;
    reject(q, true, startup, ScaleRead::WrongSource);
    q = request;
    q.high = 1;
    reject(q, true, startup, ScaleRead::WrongAdapter);
    q = request;
    q.low = 0x9A5F;
    reject(q, true, startup, ScaleRead::WrongAdapter);
    assert(read_source_scale(q, true, 0x9A5F, 0, startup) == ScaleRead::Ok);
}

int main() {
    scale_query();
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
