#pragma once
#include <cstddef>
#include "panel_metrics.hpp"

namespace pn::win32k::panel_detail {

// The phone Settings caller supplies a source header and reads three signed
// step offsets relative to the suggested scale. No percentage goes on the wire.
constexpr std::int32_t kGetSourceScale = -3;
struct ScaleOffsets {
    std::int32_t minimum, current, maximum;
};
static_assert(sizeof(ScaleOffsets) == 12);

inline ScaleOffsets offsets(const Details& d) {
    // WinDroid has no user override. NtGdiGetCurrentDpiInfo also reports
    // current == suggested. Use the full panel range before UI filtering.
    return {-static_cast<std::int32_t>(d.step), 0, static_cast<std::int32_t>(d.last - d.step)};
}

struct SourceScaleQuery {
    std::int32_t type;
    u32 size, low, high, source;
    ScaleOffsets result;
};
static_assert(sizeof(SourceScaleQuery) == 32);
static_assert(offsetof(SourceScaleQuery, result) == 20);

enum class ScaleRead : unsigned { Ok, Disabled, WrongSize, WrongAdapter, WrongSource, NoPanel, BadBuffer };

inline ScaleRead read_source_scale(SourceScaleQuery& q, bool enabled, u32 low, u32 high, PanelMode mode) {
    if (!enabled) return ScaleRead::Disabled;
    if (q.type != kGetSourceScale || q.size != sizeof(q)) return ScaleRead::WrongSize;
    if (q.low != low || q.high != high) return ScaleRead::WrongAdapter;
    if (q.source != 0) return ScaleRead::WrongSource;
    if (!mode.width || !mode.height) return ScaleRead::NoPanel;
    q.result = offsets(metrics(mode));
    return ScaleRead::Ok;
}
}  // namespace pn::win32k::panel_detail
