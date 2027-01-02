// Windows-only host ABI check: decode the emulator's packets with standard Windows-compatible header types.
// This executes no guest or operating system display calls.
#define NOMINMAX
#include <windows.h>
#include <cassert>
#include <array>
#include <cstring>
#include <cstdio>
#include "../src/win32k/display_topology.hpp"
using namespace pn::win32k;
template<class T, class A> T decode(const A& arr) {
    static_assert(sizeof(T)==sizeof(A));
    T val{}; std::memcpy(&val,arr.data(),sizeof val); return val;
}
int main() {
    for (auto size : std::array<PanelMode,3>{{{1280,720},{1968,2184},{1080,2520}}}) {
        auto top = DisplayTopology::internal({1440,2560}).extended(size).value();
        for(unsigned i=0;i<2;++i){
            auto p = decode<DISPLAYCONFIG_PATH_INFO>(top.path(i,0x9a5e,0));
            auto s = decode<DISPLAYCONFIG_MODE_INFO>(top.source(i,0x9a5e,0));
            auto t = decode<DISPLAYCONFIG_MODE_INFO>(top.target(i,0x9a5e,0));
            const auto o = top.outputs[i];
            assert(p.sourceInfo.id==i && p.targetInfo.id==i);
            assert(p.sourceInfo.adapterId.LowPart==0x9a5e && p.targetInfo.adapterId.LowPart==0x9a5e);
            assert(p.sourceInfo.modeInfoIdx==i*2 && p.targetInfo.modeInfoIdx==i*2+1);
            assert(p.sourceInfo.statusFlags==DISPLAYCONFIG_SOURCE_IN_USE);
            assert(p.targetInfo.statusFlags==DISPLAYCONFIG_TARGET_IN_USE && p.targetInfo.targetAvailable);
            assert(p.flags==DISPLAYCONFIG_PATH_ACTIVE);
            assert(p.targetInfo.outputTechnology==(i? DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI:DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL));
            assert(p.targetInfo.rotation==DISPLAYCONFIG_ROTATION_IDENTITY && p.targetInfo.scaling==DISPLAYCONFIG_SCALING_IDENTITY);
            assert(p.targetInfo.refreshRate.Numerator==60 && p.targetInfo.refreshRate.Denominator==1);
            assert(s.infoType==DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE && s.id==i);
            assert(t.infoType==DISPLAYCONFIG_MODE_INFO_TYPE_TARGET && t.id==i);
            assert(s.sourceMode.width==o.mode.width && s.sourceMode.height==o.mode.height);
            assert(s.sourceMode.position.x==o.left && s.sourceMode.position.y==o.top);
            assert(s.sourceMode.pixelFormat==DISPLAYCONFIG_PIXELFORMAT_32BPP);
            const auto v=t.targetMode.targetVideoSignalInfo;
            assert(v.pixelRate==o.mode.pixel_rate());
            assert(v.activeSize.cx==o.mode.width && v.activeSize.cy==o.mode.height);
            assert(v.totalSize.cx==o.mode.width && v.totalSize.cy==o.mode.height);
            assert(v.vSyncFreq.Numerator==60 && v.vSyncFreq.Denominator==1);
            assert(v.scanLineOrdering==DISPLAYCONFIG_SCANLINE_ORDERING_PROGRESSIVE);
            std::printf("path %u %u %u %ux%u offset %ld,%ld\n",i,p.sourceInfo.id,p.targetInfo.id,s.sourceMode.width,s.sourceMode.height,s.sourceMode.position.x,s.sourceMode.position.y);
        }
    }
    std::printf("ABI layout %zu/%zu and three dual layouts passed\n",sizeof(DISPLAYCONFIG_PATH_INFO),sizeof(DISPLAYCONFIG_MODE_INFO));
}
