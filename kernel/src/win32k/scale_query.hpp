#pragma once
#include <cstddef>
#include "scale_trial.hpp"

namespace pn::win32k::panel_detail {

// The phone Settings caller supplies a source header and reads three signed
// step offsets relative to the suggested scale. No percentage goes on the wire.
constexpr std::int32_t kGetSourceScale = -3;
struct ScaleOffsets {
    std::int32_t minimum, current, maximum;
};
static_assert(sizeof(ScaleOffsets) == 12);

inline ScaleOffsets offsets(const Details& d) {
    // Effective scale differs from the suggestion only in a single trial session.
    return {-static_cast<std::int32_t>(d.step), d.scale == kScales[d.step] ? 0 : -1, static_cast<std::int32_t>(d.last - d.step)};
}

struct SourceScaleQuery {
    std::int32_t type;
    u32 size, low, high, source;
    ScaleOffsets result;
};
static_assert(sizeof(SourceScaleQuery) == 32);
static_assert(offsetof(SourceScaleQuery, result) == 20);

enum class ScaleRead : unsigned { Ok, Disabled, WrongSize, WrongAdapter, WrongSource, NoPanel, BadBuffer };

inline ScaleRead read_source_scale(SourceScaleQuery& q, bool enabled, u32 low, u32 high, PanelMode mode, bool trial = false, bool tablet_profile = false, PanelMode external = {}) {
    if (!enabled) return ScaleRead::Disabled;
    if (q.type != kGetSourceScale || q.size != sizeof(q)) return ScaleRead::WrongSize;
    if (q.low != low || q.high != high) return ScaleRead::WrongAdapter;
    if (q.source > 1 || (q.source == 1 && (!external.width || !external.height))) return ScaleRead::WrongSource;
    if (!mode.width || !mode.height) return ScaleRead::NoPanel;
    q.result = offsets(q.source == 0 ? effective(mode, trial, tablet_profile) : external_metrics(external));
    return ScaleRead::Ok;
}
}  // namespace pn::win32k::panel_detail
