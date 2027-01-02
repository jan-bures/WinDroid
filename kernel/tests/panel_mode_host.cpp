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
    const auto ext_request = q;
    assert(read_source_scale(q, true, 0x9A5E, 0, startup, false, false, {1968, 2184}) == ScaleRead::Ok);
    assert(std::memcmp(&q, &ext_request, 20) == 0);
    assert(q.result.minimum == -2 && q.result.current == 0 && q.result.maximum == 0);
    assert(kScales[-q.result.minimum + q.result.current] == 150);
    const auto ext = external_metrics({1968, 2184});
    assert(ext.dpi[0] == 144 && ext.dpi[1] == 144 && ext.scale == 150);
    const auto phone = metrics(startup);
    const auto reference = external_metrics({1280, 720});
    assert(monitor_dpi_values(phone, 0, true)[0] == 384);
    assert(monitor_dpi_values(reference, 0, true)[0] == 144);
    assert(monitor_dpi_values(reference, 0, false)[0] == 96);
    assert(monitor_dpi_values(phone, 0, false)[0] == 96);
    for (unsigned type : {1u, 2u}) {
        assert(monitor_dpi_values(reference, type, true)[0] == 144);
        assert(monitor_dpi_values(reference, type, true)[1] == 144);
        const auto raw = monitor_dpi_values(phone, type, true);
        assert(raw[0] == (type == 1 ? phone.angular_dpi[0] : phone.dpi[0]));
        assert(raw[1] == (type == 1 ? phone.angular_dpi[1] : phone.dpi[1]));
    }
    q.source = 2;
    const auto invalid = q;
    assert(read_source_scale(q, true, 0x9A5E, 0, startup, false, false, {1968, 2184}) == ScaleRead::WrongSource);
    assert(std::memcmp(&q, &invalid, sizeof q) == 0);
    q = request;
    q.high = 1;
    reject(q, true, startup, ScaleRead::WrongAdapter);
    q = request;
    q.low = 0x9A5F;
    reject(q, true, startup, ScaleRead::WrongAdapter);
    assert(read_source_scale(q, true, 0x9A5F, 0, startup) == ScaleRead::Ok);
}

static void scale_trial() {
    using namespace pn::win32k::panel_detail;
    constexpr PanelMode mode{1440, 2560};
    constexpr SetSourceScale down{-4, 24, 0x9A5E, 0, 0, -1};
    ScaleTrial trial;
    const auto submit = [&](SetSourceScale packet, unsigned role = 5, PanelMode screen = PanelMode{1440, 2560}) {
        return trial.request(packet, role, down.low, down.high, screen, 200);
    };
    assert(submit(down) == SetResult::Closed);
    assert(trial.arm(100) && !trial.arm(101));
    assert(submit(down, 0) == SetResult::Caller);
    assert(submit(down, 5, {1080, 2520}) == SetResult::Panel);
    assert(submit(down, 4, {1968, 2184}) == SetResult::Panel);
    auto q = down;
    q.type = -3;
    assert(submit(q) == SetResult::Packet);
    for (unsigned size : {0u, 20u, 23u, 25u, 32u, UINT32_MAX}) {
        q = down;
        q.size = size;
        assert(submit(q) == SetResult::Packet);
    }
    q = down;
    ++q.low;
    assert(submit(q) == SetResult::Adapter);
    q = down;
    ++q.high;
    assert(submit(q) == SetResult::Adapter);
    q = down;
    ++q.source;
    assert(submit(q) == SetResult::Source);
    for (int step : {INT32_MIN, -9, -2, 1, 2, INT32_MAX}) {
        q = down;
        q.offset = step;
        assert(submit(q) == SetResult::Offset);
    }
    assert(!trial.take(true, 201));  // no rejected packet can trigger an override
    assert(trial.arm(100) && submit(down) == SetResult::Ok);
    assert(submit(down) == SetResult::Closed && !trial.arm(300));
    assert(!trial.take(false, 301) && !trial.take(true, 302));  // crash, then a stale reboot
    assert(trial.arm(100) && submit(down) == SetResult::Ok);
    trial.cancel();
    assert(!trial.take(true, 300));
    assert(trial.arm(100) && submit(down) == SetResult::Ok);
    q = down;
    q.offset = 0;
    assert(submit(q) == SetResult::Ok && !trial.take(true, 300));
    assert(trial.arm(100));
    assert(trial.request(down, 5, down.low, 0, mode, 100 + trial.window) == SetResult::Closed);
    assert(!trial.take(true, 200 + trial.window));
    assert(trial.arm(100) && submit(down) == SetResult::Ok);
    assert(!trial.take(true, 200 + trial.window));
    assert(trial.arm(100) && submit(down, 4) == SetResult::Ok);
    const auto initial = effective(mode, false);
    assert(initial.scale == 400 && offsets(initial).current == 0);
    const bool once = trial.take(true, 301);
    assert(once && !trial.take(true, 302));
    const auto changed = effective(mode, once);
    assert(changed.scale == 350 && changed.scale * 96 / 100 == 336 && kScales[changed.step] == 400);
    assert(changed.width_mm == initial.width_mm && changed.height_mm == initial.height_mm);
    assert(changed.dpi[0] == initial.dpi[0] && changed.dpi[1] == initial.dpi[1]);
    SourceScaleQuery read{-3, 32, down.low, 0, 0, {}};
    assert(read_source_scale(read, true, down.low, 0, mode, once) == ScaleRead::Ok);
    assert(read.result.minimum == -9 && read.result.current == -1 && read.result.maximum == 1);
    assert(effective({1080, 2520}, once).scale == 300);
    assert(effective(mode, false).scale == 400);
    assert(read_source_scale(read, true, down.low, 0, mode, false) == ScaleRead::Ok && !read.result.current);
}

int main() {
    scale_trial();
    scale_query();
    using pn::win32k::panel_detail::metrics;
    const auto initial = metrics({1440, 2560});
    assert(initial.scale == 400 && initial.width_mm == 65 && initial.height_mm == 115);
    const auto cover = metrics({1080, 2520});
    assert(cover.scale == 300 && cover.width_mm == 52 && cover.height_mm == 121);
    const auto inner = metrics({1968, 2184});
    assert(inner.scale == 400 && inner.width_mm == 88 && inner.height_mm == 98);
    // Native tablet profile is keyed by its explicit boot and exact size;
    // querying the same pixel dimensions without that profile restores stock density.
    using namespace pn::win32k::panel_detail;
    const auto tablet = metrics({1968, 2184}, true);
    assert(tablet.scale == 250 && tablet.width_mm == 136 && tablet.height_mm == 151);
    assert(tablet.dpi[0] < inner.dpi[0] && tablet.dpi[1] < inner.dpi[1]);
    assert(tablet.step == 6 && effective({1968, 2184}, false, true).scale == 250);
    assert(metrics({1968, 2184}).scale == 400);
    assert(metrics({1080, 2520}, true).scale == cover.scale);
    assert(metrics({1440, 2560}, true).scale == initial.scale);
    SourceScaleQuery query{-3, 32, 0x9A5E, 0, 0, {}};
    assert(read_source_scale(query, true, 0x9A5E, 0, {1968, 2184}, false, true) == ScaleRead::Ok);
    assert(query.result.minimum == -6 && query.result.current == 0);
    const auto rotated = metrics({2184, 1968});
    assert(rotated.width_mm == inner.height_mm && rotated.dpi[1] == inner.dpi[0]);
    const auto back = metrics({1080, 2520});
    assert(back.scale == cover.scale && back.dpi[0] == cover.dpi[0] && back.dpi[1] == cover.dpi[1]);
}
