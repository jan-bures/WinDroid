#include "../src/win32k/display_topology.hpp"
#include <cassert>
#include <limits>
#include <string_view>
using namespace pn::win32k;

static void stock(PanelMode mode) {
    constexpr std::uint32_t luid = 0x9a5e;
    const auto t = DisplayTopology::internal(mode);
    const std::array<std::uint32_t,18> old_path{luid,0,0,0,1,luid,0,0,1,
        0x80000000,1,1,60,1,1,1,1,1};
    const std::array<std::uint32_t,16> old_source{1,0,luid,0,mode.width,mode.height,4};
    assert(t.count == 1 && t.mode_count() == 2 && t.topology_id() == 1);
    assert(t.path(0,luid,0) == old_path);
    assert(t.source(0,luid,0) == old_source);
    auto target = t.target(0,luid,0);
    assert(target[0] == 2 && target[1] == 0 && target[2] == luid && target[3] == 0);
    assert((std::uint64_t(target[5]) << 32 | target[4]) == mode.pixel_rate());
    const auto sig = mode.signal();
    for (unsigned i=0;i<sig.size();++i) assert(target[6+i] == sig[i]);
}
int main() {
    static_assert(shared_monitor_flags(0, false) == 0);
    static_assert(shared_monitor_flags(0, true) == 1);
    static_assert(shared_monitor_flags(1, false) == 0);
    static_assert(shared_monitor_flags(0x20, true) == 0x21);
    static_assert(shared_monitor_flags(0x21, false) == 0x20);
    static_assert(shared_work_rect_offset(false) == 0x2c);
    static_assert(shared_work_rect_offset(true) == 0x4c);
    static_assert(shared_work_rect_offset(true) >= 0x1c + 16);
    static_assert(shared_work_rect_offset(true) + 16 <= 0x200);
    static_assert(kSharedMonitorBounds[0] == 0x1c && kSharedMonitorBounds[1] == 0x2c && kSharedMonitorBounds[2] == 0x3c);
    static_assert(kSharedMonitorWork[0] == 0x4c && kSharedMonitorWork[1] == 0x5c && kSharedMonitorWork[2] == 0x6c);
    static_assert(kSharedVirtualBounds[0] == 0x18 && kSharedVirtualBounds[1] == 0x28 && kSharedVirtualBounds[2] == 0x38);
    static_assert(kSharedMonitorBounds[2] + 16 == kSharedMonitorWork[0]);
    static_assert(kSharedMonitorWork[2] + 16 <= 0x200);
    static_assert(kSharedVirtualBounds[2] + 16 <= 0x1000);
    const auto phone_name = monitor_gdi_name(0);
    const auto external_name = monitor_gdi_name(1);
    assert(phone_name && external_name && sizeof(*phone_name) == 64);
    assert(std::u16string_view(phone_name->data()) == u"\\\\.\\DISPLAY1");
    assert(std::u16string_view(external_name->data()) == u"\\\\.\\DISPLAY2");
    assert(*phone_name != *external_name);
    for (unsigned i = 12; i < phone_name->size(); ++i) assert(!(*phone_name)[i] && !(*external_name)[i]);
    assert(!monitor_gdi_name(-1) && !monitor_gdi_name(2));
    static_assert(declared_present_source(0,0) == kNoPresentSource);
    static_assert(declared_present_source(2,1) == kNoPresentSource);
    static_assert(declared_present_source(1,0) == 0);
    static_assert(declared_present_source(3,1) == 1);
    static_assert(declared_present_source(1,kNoPresentSource) == kNoPresentSource);
    stock({1440,2560}); stock({1080,2520}); stock({1968,2184});
    auto primary = DisplayTopology::internal({1080,2520});
    auto dual = primary.extended({1968,2184});
    assert(dual && dual->count == 2 && dual->mode_count() == 4 && dual->topology_id() == 4);
    assert(primary.count == 1 && primary.mode_count() == 2);
    assert(dual->path(0,0x9a5e,0) == primary.path(0,0x9a5e,0));
    const auto p = dual->path(1,0x9a5e,0);
    const auto s = dual->source(1,0x9a5e,0);
    const auto t = dual->target(1,0x9a5e,0);
    assert(p[2] == 1 && p[3] == 2 && p[7] == 1 && p[8] == 3 && p[9] == 5);
    assert(s[1] == 1 && s[4] == 1968 && s[5] == 2184 && s[7] == 1080 && s[8] == 0);
    assert(t[1] == 1 && t[10] == 1968 && t[11] == 2184);
    const auto a = dual->outputs[0].rectangle(), b = dual->outputs[1].rectangle();
    assert(a[2] == b[0] && b[2] == 3048 && b[3] == 2184);
    assert((dual->bounds() == std::array<std::int32_t,4>{0,0,3048,2520}));
    assert(primary.bounds() == a);
    assert(dual->source_for_rect({0,0,100,100}) == 0);
    assert(dual->source_for_rect({1100,0,2100,1000}) == 1);
    assert(dual->source_for_rect({1000,0,1200,100}) == 1);
    assert(dual->source_for_rect({4000,100,4100,200}) == 1);
    assert(dual->source_for_rect({-4000,100,-3900,200}) == 0);
    assert((dual->local_to_desktop(1,0,0) == std::array<std::int32_t,2>{1080,0}));
    assert((dual->local_to_desktop(1,1967,2183) == std::array<std::int32_t,2>{3047,2183}));
    assert(!dual->local_to_desktop(1,1968,0) && !dual->local_to_desktop(1,0,2184));
    assert(!dual->local_to_desktop(1,-1,0) && !primary.local_to_desktop(1,0,0));
    assert(!dual->extended({1920,1080}));
    assert(!primary.extended({0,1080}) && !primary.extended({3841,1080}));
    assert(!DisplayTopology::internal({0,0}).extended({1920,1080}));
}
