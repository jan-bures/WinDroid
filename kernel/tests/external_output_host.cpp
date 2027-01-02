#include "../src/win32k/external_output.hpp"
#include "../src/win32k/external_inventory.hpp"

static_assert(pn::win32k::terminal_device_visible(1, false));
static_assert(pn::win32k::terminal_device_visible(2, false));
static_assert(!pn::win32k::terminal_device_visible(3, false));
static_assert(!pn::win32k::terminal_device_visible(4, false));
static_assert(pn::win32k::terminal_device_visible(3, true));
static_assert(!pn::win32k::terminal_device_visible(4, true));
static_assert(pn::win32k::terminal_device_visible(4, true, true));
static_assert(!pn::win32k::terminal_device_visible(5, true, true));
#include <cassert>
#include <array>
using namespace pn::win32k;
int main() {
    ExternalFacilities ext;
    assert(!ext.mark(ExternalFacilities::Host));
    assert(!ext.prepare({0,1080}) && !ext.prepare({3841,1080}));
    assert(ext.prepare({1968,2184}) && !ext.ready());
    assert(ext.pixel_bytes() == 1968u*2184u*4u);
    assert(!ext.prepare({1920,1080}));
    assert(ext.topology({1080,2520}).count == 1);
    for (auto f : {ExternalFacilities::Monitor, ExternalFacilities::Pnp, ExternalFacilities::Terminal,
                   ExternalFacilities::Graphics, ExternalFacilities::Host}) {
        assert(ext.mark(f) && !ext.ready());
        assert(ext.topology({1080,2520}).count == 1);
    }
    assert(ext.mark(ExternalFacilities::Input) && ext.ready());
    assert(ext.topology({1080,2520}).count == 2);
    assert(ext.topology({1080,2520}).outputs[1].mode.width == 1968);
    assert(ext.topology({0,0}).count == 1);
    // A dock prepared before boot must stay invisible until actual attach,
    // even when all backed facilities are negotiated. Attachment is one-shot.
    ExternalFacilities dock;
    assert(!dock.attach());
    assert(dock.prepare({1968,2184}, true) && !dock.attach());
    for (auto facility : {ExternalFacilities::Monitor, ExternalFacilities::Pnp, ExternalFacilities::Terminal,
                          ExternalFacilities::Graphics, ExternalFacilities::Host, ExternalFacilities::Input})
        assert(dock.mark(facility) && !dock.ready());
    assert(dock.backed() && dock.topology({1440,2560}).count == 1);
    assert(dock.attach() && dock.ready() && !dock.attach());
    assert(dock.topology({1440,2560}).count == 2);
    ExternalFacilities cold;
    assert(cold.prepare({1280,720}, true));
    assert(!cold.arm_cold(true,true,true));
    for (auto facility : {ExternalFacilities::Pnp, ExternalFacilities::Terminal, ExternalFacilities::Graphics,
                          ExternalFacilities::Host, ExternalFacilities::Input}) assert(cold.mark(facility));
    assert(!cold.arm_cold(false,true,true) && !cold.arm_cold(true,false,true) && !cold.arm_cold(true,true,false));
    assert(cold.arm_cold(true,true,true) && !cold.arm_cold(true,true,true));
    assert(!cold.complete_cold() && cold.topology({1440,2560}).count == 1);
    assert(cold.mark(ExternalFacilities::Monitor) && cold.complete_cold() && cold.ready());
    assert(cold.topology({1440,2560}).count == 2 && !cold.complete_cold() && !cold.attach());
    // Two independent planes. Dirty copy and conversion affect only target.
    std::array<std::uint32_t,6> first{1,2,3,4,5,6}, out{9,9,9,9,9,9};
    std::array<std::uint32_t,8> src{0xFF112233,2,3,0,4,5,6,0};
    const auto untouched = first;
    assert(copy_output_rect(out.data(),sizeof out,src.data(),sizeof src,16,{3,2},{-1,0,2,1},true));
    assert(out[0] == 0xFF332211 && out[1] == 0x20000 && out[2] == 9 && out[3] == 9);
    assert(first == untouched);
    const auto copied = out;
    assert(!copy_output_rect(out.data(),sizeof out,src.data(),sizeof src,8,{3,2},{0,0,3,2},false));
    assert(!copy_output_rect(out.data(),sizeof out-1,src.data(),sizeof src,16,{3,2},{0,0,3,2},false));
    assert(!copy_output_rect(out.data(),sizeof out,src.data(),sizeof src-8,16,{3,2},{0,0,3,2},false));
    assert(!copy_output_rect(out.data(),sizeof out,src.data(),sizeof src,16,{3,2},{8,0,9,1},false));
    assert(out == copied);
    assert(copy_output_rect(out.data(),sizeof out,src.data(),sizeof src,16,{3,2},{0,0,3,2},false));
    const std::array<std::uint32_t,6> expected{0xFF112233,2,3,4,5,6};
    assert(out == expected && first == untouched);
    std::array<std::uint32_t,8> black{0xFF000000,0,0,0xFF112233,0,0xFF000000,0,0};
    assert(!plane_has_rgb(black.data(),sizeof black,16,{3,2},{0,0,3,2})); // padding ignored
    black[5] = 0x00001000;
    assert(plane_has_rgb(black.data(),sizeof black,16,{3,2},{0,0,3,2}));
    assert(!plane_has_rgb(black.data(),sizeof black,16,{3,2},{0,0,3,1}));
    assert(!plane_has_rgb(black.data(),sizeof black-16,16,{3,2},{0,0,3,2}));
    assert(!plane_has_rgb(black.data(),sizeof black,8,{3,2},{0,0,3,2}));
    assert(!plane_has_rgb(black.data(),sizeof black,16,{3,2},{4,0,8,2}));
}
