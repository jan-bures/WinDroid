#pragma once
#include <atomic>
#include <cstddef>
#include "panel_metrics.hpp"

namespace pn::win32k::panel_detail {

// Only the internal panel and the adjacent, asset-backed 350% step are in this trial.
inline bool trial_panel(PanelMode mode) {
    return mode.width == 1440 && mode.height == 2560;
}
inline Details effective(PanelMode mode, bool trial, bool tablet_profile = false) {
    auto d = metrics(mode, tablet_profile);
    if (trial && trial_panel(mode) && d.step > 0 && d.scale == 400 && kScales[d.step - 1] == 350)
        d.scale = kScales[d.step - 1];
    return d;  // step, last, physical DPI and glass dimensions remain hardware properties
}

// Build 15254 source request used by DisplaySettingsHandlers. No variable-sized tail.
struct SetSourceScale {
    std::int32_t type;
    u32 size, low, high, source;
    std::int32_t offset;
};
static_assert(sizeof(SetSourceScale) == 24 && offsetof(SetSourceScale, offset) == 20);

enum class SetResult : unsigned { Ok, Closed, Packet, Adapter, Source, Panel, Offset, Caller, Buffer };

// Shared by the session host and the Settings broker. No file or registry value.
// The deadline is monotonic milliseconds. A committed request may be cancelled
// but never rearmed or transferred to another session by a crash restart.
class ScaleTrial {
    using Time = std::uint64_t;
    static constexpr Time pending = Time{1} << 63;
    std::atomic<Time> state{0};
public:
    static constexpr Time window = 180000;
    bool arm(Time now) {
        auto old = state.load();
        if ((old & ~pending) > now || now >= pending - window) return false;
        return state.compare_exchange_strong(old, now + window);
    }
    void cancel() { state.store(0); }
    SetResult request(const SetSourceScale& q, unsigned role, u32 low, u32 high, PanelMode mode, Time now) {
        auto old = state.load();
        if ((old & ~pending) <= now) return SetResult::Closed;
        if (role != 4 && role != 5) return SetResult::Caller;
        if (q.type != -4 || q.size != sizeof(q)) return SetResult::Packet;
        if (q.low != low || q.high != high) return SetResult::Adapter;
        if (q.source != 0) return SetResult::Source;
        if (!trial_panel(mode) || effective(mode, true).scale != 350) return SetResult::Panel;
        if (q.offset != -1 && q.offset != 0) return SetResult::Offset;
        if ((old & pending) && q.offset != 0) return SetResult::Closed;
        const Time next = q.offset == 0 ? 0 : pending | (now + window);
        return state.compare_exchange_strong(old, next) ? SetResult::Ok : SetResult::Closed;
    }
    bool take(bool deliberate_reboot, Time now) {
        const auto old = state.exchange(0);
        return deliberate_reboot && (old & pending) && now < (old & ~pending);
    }
};
}  // namespace pn::win32k::panel_detail
