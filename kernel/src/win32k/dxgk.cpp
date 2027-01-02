// The graphics kernel's calls (D3DKMT* in gdi32, as the Windows driver kit's d3dkmthk.h has them).
// There is always the software adapter Windows calls the Microsoft Basic Render Driver: its
// user-mode half, d3d10warp.dll, draws with the CPU, so what is left for the kernel is
// bookkeeping of memory and synchronization. The phone's GPU is a second one (gpu.cpp).
#include <unistd.h>

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "../boot.hpp"
#include "../fs.hpp"
#include "../log.hpp"
#include "../spawn.hpp"
#include "../display_probe.hpp"
#include "../debug.hpp"
#include "../uix_boot_metrics.hpp"
#include "../dcomp/driver.hpp"
#include "../syscall.hpp"
#include "../vm.hpp"
#include "../wow/wow.hpp"
#include "dcomp.hpp"
#include "dxgk.hpp"
#include "gpu.hpp"
#include "host.hpp"
#include "draw.hpp"
#include "internal.hpp"
#include "panel.hpp"
#include "scale_query.hpp"
#include "panel_mode.hpp"
#include "display_topology.hpp"
#include "win32k.hpp"
#include "window.hpp"

namespace pn::win32k {

namespace {

// What a context gets to write its commands to: bytes, allocations (8 bytes each), patches (24).
constexpr u32 kCommands = 0x10000, kAllocations = 0x1000, kPatches = 0x1000;
constexpr u32 kBuffers = kCommands + kAllocations * 8 + kPatches * 24;

// The software adapter, and the phone's GPU, whose user-mode half is driver/umd (pntd3d.dll).
constexpr u32 kAdapter = 0x40000040, kGpu = ::gpu::kGpuAdapter;
constexpr u32 kLuidLow = 0x9A5E, kGpuLuidLow = 0x9A5F, kLuidHigh = 0;

// D3DKMT_ADAPTERINFO {hAdapter, LUID, NumOfSources, bPrecisePresentRegionsPreferred}
constexpr u32 kAdapterInfo[2][5] = {{kGpu, kGpuLuidLow, kLuidHigh, 1, 0}, {kAdapter, kLuidLow, kLuidHigh, 0, 0}};

bool have_gpu() {
    static const bool yes = [] {
        const char* v = std::getenv("POCKETNT_GPU");  // 0: do without it
        if ((v && *v == '0') || (!v && windows_mobile()) || !gpu_available()) return false;
        ResolvedPath rp;
        return nt_success(resolve_nt_path(u"\\??\\C:\\Windows\\System32\\pntd3d.dll", rp)) && rp.exists;  // and the driver
    }();
    return yes;
}
// Two adapters on the desktop. The phone's programs know one only, the one with the display, and take whatever driver
// the kernel names for it: the GPU's for the few programs that draw much, WARP for all others and for dwm.exe. What they
// share has WARP's layout (make_shared in driver/umd).
bool two_adapters() { return !windows_mobile() && have_gpu(); }
bool chosen_for_gpu() {
    static const bool yes = [] {
        if (!have_gpu()) return false;
        std::string all = std::getenv("POCKETNT_GPU"), me = narrow(process().image_path.substr(process().image_path.rfind(u'\\') + 1));
        if (all == "1") return is_start();
        all = "," + all + ",", me = "," + me + ",";
        return strcasestr(all.c_str(), me.c_str()) != nullptr;
    }();
    return yes;
}
bool on_gpu(u32 adapter) {
    if (two_adapters()) return adapter == kGpu;
    if (adapter != kAdapter || !windows_mobile()) return false;
    if (chosen_for_gpu() && gpu_fit()) return true;
    if (is_start()) {
        const char* v = std::getenv("POCKETNT_GPU");
        start_uses_warp(!v || *v == '0'    ? "the GPU driver is switched off"
                        : !gpu_available() ? "the app has no pntgpu"
                        : !have_gpu()      ? "the drive has no pntd3d.dll"
                        : !chosen_for_gpu() ? "POCKETNT_GPU names other programs"
                                            : nullptr);
    }
    return false;
}
// The adapter the display is on.
u32 display_luid() { return two_adapters() ? kGpuLuidLow : kLuidLow; }
bool is_luid(const u32* luid) { return luid[1] == kLuidHigh && (luid[0] == kLuidLow || (luid[0] == kGpuLuidLow && two_adapters())); }
const char16_t* adapter_name(bool gpu) { return gpu ? u"PocketNT Graphics (Vulkan)" : u"Microsoft Basic Render Driver"; }
// {vendor, device}
constexpr u32 kIds[2][2] = {{0x1414, 0x8C}, {0x1010, 0x4E54}};

void put(u64 at, std::u16string_view v) {
    std::memcpy(gp<void>(at), v.data(), v.size() * 2);
    *gp<u16>(at + v.size() * 2) = 0;
}

NTSTATUS list_adapters(u64 count_at, u64 list) {
    u32& n = *gp<u32>(count_at);
    u32 all = two_adapters() ? 2 : 1;
    if (list) {
        if (n < all) return st::BUFFER_TOO_SMALL;
        std::memcpy(gp<void>(list), kAdapterInfo[2 - all], all * sizeof kAdapterInfo[0]);
        if (all == 1 && windows_mobile()) gp<u32>(list)[3] = current_display_topology().count;  // the window manager needs an adapter with the display
    }
    n = all;
    return st::SUCCESS;
}

}  // namespace

namespace dxgk {
Object::~Object() {
    u64 whole = 0;
    if (owned) AddressSpace::get().free(memory, whole, MEM_RELEASE);
    if (view) AddressSpace::get().unmap_view(view);
}
u64 Object::seen() {
    if (!wow::active() || !in_session(memory)) return memory;
    static std::mutex mu;
    std::lock_guard lk(mu);
    const u64 from = align_down(memory, kPage);
    if (!view) {
        const u64 all = align_up(memory + (type == Fence ? 8 : size), kPage) - from;
        NTSTATUS s = AddressSpace::get().map_view(view, all, MEM_MAPPED, type == Fence ? PAGE_READONLY : PAGE_READWRITE, kSessionFd,
                                                  from - kSessionBase, true, nullptr, wow::zero_bits());
        if (!nt_success(s)) return view = 0;
    }
    return view + (memory - from);
}
bool is_adapter(u32 h) { return h == kAdapter || (h == kGpu && two_adapters()); }
std::mutex g_mu;
std::condition_variable g_work_done;
static std::unordered_map<u32, std::shared_ptr<Object>> g_objects;
static u32 g_next = 0x80000000;

u32 add(std::shared_ptr<Object> o) {
    std::lock_guard lk(g_mu);
    g_next += 0x40;
    g_objects[g_next] = std::move(o);
    return g_next;
}
std::shared_ptr<Object> find(u32 h, Object::Type type) {
    std::lock_guard lk(g_mu);
    auto it = g_objects.find(h);
    return it != g_objects.end() && it->second->type == type ? it->second : nullptr;
}
bool drop(u32 h) {
    std::lock_guard lk(g_mu);
    return g_objects.erase(h) != 0;
}

}  // namespace dxgk
using namespace dxgk;

// D3DKMT_ENUMADAPTERS3 {Filter:64, NumAdapters:32, pAdapters}
NTSYS(NtDxgkEnumAdapters3) {
    if (!c.arg(0)) return st::INVALID_PARAMETER;
    return list_adapters(c.arg(0) + 8, *gp<u64>(c.arg(0) + 0x10));
}
// D3DKMT_ENUMADAPTERS2 {NumAdapters:32, pAdapters}
NTSYS(NtGdiDdDDIEnumAdapters2) {
    if (!c.arg(0)) return st::INVALID_PARAMETER;
    return list_adapters(c.arg(0), *gp<u64>(c.arg(0) + 8));
}
// D3DKMT_ENUMADAPTERS {NumAdapters:32, Adapters[16]}
NTSYS(NtGdiDdDDIEnumAdapters) {
    if (!c.arg(0)) return st::INVALID_PARAMETER;
    *gp<u32>(c.arg(0)) = 16;
    return list_adapters(c.arg(0), c.arg(0) + 4);
}
// D3DKMT_OPENADAPTERFROMLUID {LUID, hAdapter out}
NTSYS(NtGdiDdDDIOpenAdapterFromLuid) {
    u64 p = c.arg(0);
    if (!p || !is_luid(gp<u32>(p))) return st::INVALID_PARAMETER;
    *gp<u32>(p + 8) = *gp<u32>(p) == kGpuLuidLow ? kGpu : kAdapter;
    return st::SUCCESS;
}
// D3DKMT_OPENADAPTERFROMHDC {hDc, hAdapter@8 out, LUID@0xC out, source@0x14 out}. Direct3D 9 finds its adapter
// this way. It gets WARP, which has Direct3D 9's driver interface too: the GPU's driver is for 10 and 11.
NTSYS(NtGdiDdDDIOpenAdapterFromHdc) {
    u64 p = c.arg(0);
    if (!p) return st::INVALID_PARAMETER;
    *gp<u32>(p + 8) = kAdapter;
    gp<u32>(p + 0xC)[0] = kLuidLow;
    gp<u32>(p + 0xC)[1] = 0;
    *gp<u32>(p + 0x14) = 0;
    if (display_probe_enabled() && display().external.facilities.ready() && AddressSpace::get().readable(p, 8)) {
        const auto d = gdi_get_as<Dc>(*gp<u64>(p), GDI_DC);
        const unsigned requested = d ? d->display_probe_request : 3u;
        if (requested == 1) PN_DISPLAY_SAMPLE(12, "extdc %u %u %u %u", 3u, requested, 0u, 1u);
        else PN_DISPLAY_SAMPLE(12, "extdc %u %u %u %u", 3u, requested, 0u, 1u);
    }
    return st::SUCCESS;
}
NTSYS(NtGdiDdDDICloseAdapter) { return st::SUCCESS; }

// D3DKMT_QUERYADAPTERINFO {hAdapter, type, data, size:32}
NTSYS(NtGdiDdDDIQueryAdapterInfo) {
    u64 p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p))) return st::INVALID_PARAMETER;
    bool gpu = on_gpu(*gp<u32>(p));
    u32 type = *gp<u32>(p + 4), size = *gp<u32>(p + 0x10);
    u64 data = *gp<u64>(p + 8);
    PN_TRACE("    adapter info %u, %u bytes", type, size);
    if (!data) return st::INVALID_PARAMETER;
    auto number = [&](u32 v) -> NTSTATUS {
        if (size < 4) return st::BUFFER_TOO_SMALL;
        std::memset(gp<void>(data), 0, size);
        *gp<u32>(data) = v;
        return st::SUCCESS;
    };
    switch (type) {
    case 0:  // UMDRIVERPRIVATE: what d3d10warp.dll wants to know of its kernel half {?, driver model,
             // flags}. Flags 8 and 0x10: it does without that half, and does not ask it
             // for its limits, so few private requests come here.
        if (size < 12) return st::BUFFER_TOO_SMALL;
        gp<u32>(data)[0] = 0;
        gp<u32>(data)[1] = 0x2000;
        gp<u32>(data)[2] = 0x1C;
        return st::SUCCESS;
    case 1:  // UMDRIVERNAME {version, name[260]}
        if (size < 0x20C) return st::BUFFER_TOO_SMALL;
        if (gpu && *gp<u32>(data) > 2) return 0xC000000F;  // for Direct3D 10 and 11 only. STATUS_NO_SUCH_FILE
        put(data + 4, gpu ? u"C:\\Windows\\System32\\pntd3d.dll" : u"C:\\Windows\\System32\\d3d10warp.dll");
        return st::SUCCESS;
    case 3:  // GETSEGMENTSIZE {dedicated video, dedicated system, shared}
        if (size < 0x18) return st::BUFFER_TOO_SMALL;
        gp<u64>(data)[0] = gp<u64>(data)[1] = 0;
        gp<u64>(data)[2] = u64(sysconf(_SC_PHYS_PAGES)) * 4096 / 2;
        return st::SUCCESS;
    case 5:  // FLIPQUEUEINFO {frames in the hardware, in software, flags}
        if (size < 12) return st::BUFFER_TOO_SMALL;
        gp<u32>(data)[0] = 1;
        gp<u32>(data)[1] = 3;
        gp<u32>(data)[2] = 0;
        return st::SUCCESS;
    case 8: case 54:  // ADAPTERREGISTRYINFO {adapter, bios, dac, chip: [260]}
        if (size < 0x820) return st::BUFFER_TOO_SMALL;
        std::memset(gp<void>(data), 0, 0x820);
        put(data, adapter_name(gpu));
        return st::SUCCESS;
    case 11: case 55: return number(0);     // CHECKDRIVERUPDATESTATUS: no driver is being replaced
    case 13: case 56: return number(gpu ? 1105 : 2000);  // DRIVERVERSION: WDDM 1.1 goes with Direct3D 11.0's driver interface, 2.0 with WARP's
    case 15: case 57: return number(gpu ? 0x3 : 0x5);   // ADAPTERTYPE: renders, and shows or is software
    case 16:  // OUTPUTDUPLCONTEXTSCOUNT {source, how many programs copy its picture}
        if (size < 8) return st::BUFFER_TOO_SMALL;
        gp<u32>(data)[1] = 0;
        return st::SUCCESS;
    case 17:  // WDDM_1_2_CAPS {preemption of graphics and of compute, flags: 0x20 software bitmaps}
        if (size < 12) return st::BUFFER_TOO_SMALL;
        gp<u32>(data)[0] = gp<u32>(data)[1] = 0;
        gp<u32>(data)[2] = 0x20;
        return st::SUCCESS;
    case 18:  // UMD_DRIVER_VERSION: as a file version
        if (size < 8) return st::BUFFER_TOO_SMALL;
        *gp<u64>(data) = 10ull << 48 | 26100ull << 16 | 1;
        return st::SUCCESS;
    case 48:  // QUERYREGISTRY {.., status@0x21c}: 2 = no such value
        if (size < 0x228) return st::BUFFER_TOO_SMALL;
        *gp<u32>(data + 0x218) = 0;
        *gp<u32>(data + 0x21C) = 2;
        return st::SUCCESS;
    case 60:  // ADAPTER_UNIQUE_GUID, as text
        if (size < 0x50) return st::BUFFER_TOO_SMALL;
        put(data, gpu ? u"{504E5400-0001-4000-8000-000000000002}" : u"{504E5400-0001-4000-8000-000000000001}");
        return st::SUCCESS;
    case 61: case 62:  // NODEPERFDATA, ADAPTERPERFDATA: no clocks or temperatures to tell
        std::memset(gp<void>(data), 0, size);
        return st::SUCCESS;
    case 65: case 66:  // DRIVER_DESCRIPTION
        if (size < 0x2000) return st::BUFFER_TOO_SMALL;
        put(data, adapter_name(gpu));
        return st::SUCCESS;
    // What later driver models can do besides, overlays and flips: none of it.
    case 19: case 20: case 22: case 23: case 25: case 27: case 28: case 38: case 39: case 40: case 43: case 44: case 45: case 46:
    case 58: case 59: case 68: case 70: case 71: case 72: case 73: case 74: case 75: case 76: case 77: case 80: case 81:
        std::memset(gp<void>(data), 0, size);
        return st::SUCCESS;
    case 24: return number(4);              // how the GPU addresses memory: each process has its own addresses
    case 30: return number(1);              // PHYSICALADAPTERCOUNT
    case 31:                                // PHYSICALADAPTERDEVICEIDS {index, vendor, device, ...}
        if (size < 0x1C) return st::BUFFER_TOO_SMALL;
        std::memset(gp<void>(data + 4), 0, 0x18);
        gp<u32>(data)[1] = kIds[gpu][0];
        gp<u32>(data)[2] = kIds[gpu][1];
        return st::SUCCESS;
    }
    PN_INFO("[dxgk] adapter info %u (%u bytes) is not known", type, size);
    return st::INVALID_PARAMETER;
}

// --- the display configuration (wingdi.h, DISPLAYCONFIG_*): one path, from the adapter's source 0
// to its target 0 ---

// DISPLAYCONFIG_VIDEO_SIGNAL_INFO {pixel rate, lines and pictures in a second, visible and total size, standard, line order}
static void describe_signal(u64 p, PanelMode mode) {
    *gp<u64>(p) = mode.pixel_rate();
    const auto rest = mode.signal();
    std::memcpy(gp<void>(p + 8), rest.data(), rest.size() * sizeof(rest[0]));
}

// One of QDC_ALL_PATHS 1, _ONLY_ACTIVE_PATHS 2, _DATABASE_CURRENT 4, perhaps with _VIRTUAL_MODE_AWARE 0x10
static bool valid_query(u32 flags) { return flags & 7 && !(flags & 7 & ((flags & 7) - 1)) && !(flags & ~0x17u); }

// NtUserGetDisplayConfigBufferSizes(flags, paths*, modes*)
NTSYS(NtUserGetDisplayConfigBufferSizes) {
    if (!c.arg(1) || !c.arg(2) || !valid_query(c.arg32(0))) return st::INVALID_PARAMETER;
    UserGuard guard;
    const auto config = current_display_topology();
    *gp<u32>(c.arg(1)) = config.count;
    *gp<u32>(c.arg(2)) = config.mode_count();
    if (config.count == 2) {
        PN_DISPLAY_SAMPLE(12, "extpaths %u %u %u %u", 0u, c.arg32(0), config.count, config.mode_count());
        if (display_probe_enabled() && display_role(process().image_path) == 1) {
            const auto who = uix_boot::graphics_callers(callers_of(*c.uc));
            PN_DISPLAY_SAMPLE(12, "extorigin %u %u %u %u", 0u, who.first, who.second, who.seen);
        }
    }
    return st::SUCCESS;
}

// NtUserQueryDisplayConfig(flags, count of paths*, paths, count of modes*, modes, topology*, 0). On the phone the
// layouts are the public ones, which MinUser.dll passes on as they are (the desktop's user32 of 26100 takes apart
// paths of 0xd8 bytes).
NTSYS(NtUserQueryDisplayConfig) {
    const u32 flags = c.arg32(0), luid = display_luid();
    const u64 paths = c.arg(2), modes = c.arg(4), topology = c.arg(5);
    // Only the opt-in external experiment is sampled. Record bounded counts,
    // never addresses or caller-owned bytes beyond the two count fields.
    const bool diagnostic = display_probe_enabled() && display().external.facilities.prepared();
    const auto count_at = [&](u64 at) -> u32 {
        return at && AddressSpace::get().readable(at, 4) ? *gp<u32>(at) : 0xffffffffu;
    };
    const u32 path_cap = diagnostic ? count_at(c.arg(1)) : 0;
    const u32 mode_cap = diagnostic ? count_at(c.arg(3)) : 0;
    const u32 presence = (c.arg(1) ? 1u : 0u) | (paths ? 2u : 0u) |
                         (c.arg(3) ? 4u : 0u) | (modes ? 8u : 0u) | (topology ? 16u : 0u);
    if (diagnostic) PN_DISPLAY_SAMPLE(24, "extcall %u %u %u %u", flags, path_cap, mode_cap, presence);
    const auto reject = [&](u32 reason, NTSTATUS status) {
        if (diagnostic) PN_DISPLAY_SAMPLE(24, "extreject %u %u %u %u", reason, flags, path_cap, mode_cap);
        return status;
    };
    if (!windows_mobile()) return reject(1, st::NOT_SUPPORTED);
    if (!valid_query(flags) || !c.arg(1) || !paths || !c.arg(3) || !modes || !topology != !(flags & 4))
        return reject(2, st::INVALID_PARAMETER);
    if (diagnostic && (!AddressSpace::get().readable(c.arg(1), 4) || !AddressSpace::get().readable(c.arg(3), 4) ||
                       !AddressSpace::get().writable(c.arg(1), 4) || !AddressSpace::get().writable(c.arg(3), 4) ||
                       (topology && !AddressSpace::get().writable(topology, 4)))) return reject(3, st::ACCESS_VIOLATION);
    // Capture one coherent internal topology. A second mode must not be
    // exposed before its own scanout, monitor and device backing exist.
    UserGuard guard;
    const auto mode = current_panel_mode();
    const auto config = current_display_topology();
    const bool fits = *gp<u32>(c.arg(1)) >= config.count && *gp<u32>(c.arg(3)) >= config.mode_count();
    *gp<u32>(c.arg(1)) = config.count;
    *gp<u32>(c.arg(3)) = config.mode_count();
    if (!fits) return reject(4, st::BUFFER_TOO_SMALL);
    if (config.count == 2) {
        PN_DISPLAY_SAMPLE(12, "extpaths %u %u %u %u", 1u, flags, config.count, config.mode_count());
        if (!AddressSpace::get().writable(paths, config.count * 0x48) ||
            !AddressSpace::get().writable(modes, config.mode_count() * 0x40)) return reject(5, st::ACCESS_VIOLATION);
    }
    for (unsigned i = 0; i < config.count; ++i) {
        const auto path = config.path(i, luid, kLuidHigh);
        const auto source = config.source(i, luid, kLuidHigh);
        const auto target = config.target(i, luid, kLuidHigh);
        std::memcpy(gp<void>(paths + i * 0x48), path.data(), sizeof path);
        std::memcpy(gp<void>(modes + i * 0x80), source.data(), sizeof source);
        std::memcpy(gp<void>(modes + i * 0x80 + 0x40), target.data(), sizeof target);
    }
    PN_DISPLAY_SAMPLE(8, "config %u %u", mode.width, mode.height);
    if (display().live.phase == LiveTrial::Target && display().live.manager == getpid()) {
        const auto signal = mode.signal();
        PN_DISPLAY_SAMPLE(8, "path %u %u %u %u %u", flags, mode.width, mode.height, signal[4], signal[5]);
    }
    if (topology) *gp<u32>(topology) = config.topology_id();
    return st::SUCCESS;
}

// The adapter that shows and the one that draws: {bus, vendor, device, subsystem x 2, revision, driver model, name}
static void describe_adapters(u64 p, bool gpu) {
    for (u64 at : {p + 0x14, p + 0x340}) {
        gp<u32>(at)[1] = kIds[gpu][0];
        gp<u32>(at)[2] = kIds[gpu][1];
        gp<u32>(at)[6] = gpu ? 1105 : 2000;
        put(at + 0x1C, adapter_name(gpu));
    }
}

// A session-scoped experiment. The current panel never changes under running clients.
NTSYS(NtUserDisplayConfigSetDeviceInfo) {
    using namespace panel_detail;
    if (!display_probe_enabled() || !windows_mobile()) return st::NOT_IMPLEMENTED;
    SetSourceScale q{};
    SetResult result = SetResult::Closed;
    if (scale_range_enabled() && !scale_trial_active() && !display().ending &&
        display().gate.confirmed == display().gate.ticket()) {
        const u64 p = c.arg(0);
        if (!p || !AddressSpace::get().readable(p, 8)) result = SetResult::Buffer;
        else {
            std::memcpy(&q, gp<void>(p), 8);
            if (q.type != -4 || q.size != sizeof(q)) result = SetResult::Packet;
            else if (!AddressSpace::get().readable(p, sizeof(q))) result = SetResult::Buffer;
            else {
                std::memcpy(&q, gp<void>(p), sizeof(q));
                result = display().scale_trial.request(q, display_role(process().image_path), display_luid(),
                                                       kLuidHigh, current_panel_mode(), display_probe_ms());
            }
        }
    }
    const auto status = result == SetResult::Ok ? st::SUCCESS :
                        result == SetResult::Buffer ? st::ACCESS_VIOLATION :
                        result == SetResult::Caller ? st::ACCESS_DENIED :
                        result == SetResult::Closed || result == SetResult::Packet ? st::NOT_IMPLEMENTED :
                        st::INVALID_PARAMETER;
    PN_DISPLAY_SAMPLE(16, "request %d %u %d %u %u", int(q.type), q.size, int(q.offset),
                      static_cast<unsigned>(result), static_cast<unsigned>(status));
    return status;
}

// NtUserDisplayConfigGetDeviceInfo(header {type, size, LUID, id})
NTSYS(NtUserDisplayConfigGetDeviceInfo) {
    u64 p = c.arg(0);
    if (!p) return st::INVALID_PARAMETER;
    i32 type = *gp<i32>(p);
    u32 size = *gp<u32>(p + 4);
    if (size < 0x14) return st::INVALID_PARAMETER;
    if (display_probe_enabled() && display_role(process().image_path) == 1) {
        UserGuard guard;
        const auto& d = display();
        static std::atomic<unsigned> samples{12}, live_samples{12};
        if (display_sample(d.gate.pending() ? live_samples : samples))
            PN_INFO("[panel] %lld %d 1 devicequery %d %u %llu", display_probe_ms(), int(getpid()),
                    int(type), size, static_cast<unsigned long long>(d.gate.ticket()));
    }
    if (type == panel_detail::kGetSourceScale && display_probe_enabled() && windows_mobile()) {
        using namespace panel_detail;
        const bool enabled = scale_range_enabled();
        SourceScaleQuery q{};
        ScaleRead status = ScaleRead::WrongSize;
        if (size == sizeof(q)) {
            if (AddressSpace::get().readable(p, size) && AddressSpace::get().writable(p, size)) {
                std::memcpy(&q, gp<void>(p), offsetof(SourceScaleQuery, result));
                const auto topology = current_display_topology();
                const auto external = topology.count == 2 ? topology.outputs[1].mode : PanelMode{};
                status = read_source_scale(q, enabled, display_luid(), kLuidHigh, current_panel_mode(), scale_trial_active(), tablet_density_active(), external);
            } else {
                status = ScaleRead::BadBuffer;
            }
        }
        if (status != ScaleRead::Ok) {
            PN_DISPLAY_SAMPLE(16, "rangefail %u %u", size, static_cast<unsigned>(status));
            return status == ScaleRead::BadBuffer ? st::ACCESS_VIOLATION : st::INVALID_PARAMETER;
        }
        std::memcpy(gp<void>(p + offsetof(SourceScaleQuery, result)), &q.result, sizeof(q.result));
        PN_DISPLAY_SAMPLE(16, "range %u %d %d %d", q.size, q.result.minimum, q.result.current, q.result.maximum);
        return st::SUCCESS;
    }
    if (type != 1 && !is_luid(gp<u32>(p + 8))) return st::INVALID_PARAMETER;
    bool gpu = *gp<u32>(p + 8) == kGpuLuidLow;
    UserGuard topology_guard;
    const auto config = current_display_topology();
    const u32 id = *gp<u32>(p + 0x10);
    const bool external = id == 1 && config.count == 2;
    if (config.count == 2) {
        PN_DISPLAY_SAMPLE(40, "extquery %d %d %u %u", int(type), i32(id), size, config.count);
        if (display_probe_enabled() && display_role(process().image_path) == 1 && (type == -2 || type == -11)) {
            const auto who = uix_boot::graphics_callers(callers_of(*c.uc));
            PN_DISPLAY_SAMPLE(16, "extorigin %u %u %u %u", type == -2 ? 1u : 2u, who.first, who.second, who.seen);
        }
    }
    const auto selected = config.outputs[external ? 1 : 0];
    const auto name = external ? u"\\\\.\\DISPLAY2" : u"\\\\.\\DISPLAY1";
    if ((type == 1 || type == 2 || type == 3 || type == 6 || type == -7) && id >= config.count)
        return st::INVALID_PARAMETER;
    switch (type) {
    case 1:  // GET_SOURCE_NAME
        if (size < 0x54) return st::INVALID_PARAMETER;
        put(p + 0x14, name);
        return st::SUCCESS;
    case 2:  // GET_TARGET_NAME {flags, technology, ids, connector, name[64], path[128]}
        if (size < 0x1A4) return st::INVALID_PARAMETER;
        std::memset(gp<void>(p + 0x14), 0, 0x1A4 - 0x14);
        *gp<u32>(p + 0x18) = selected.technology;
        put(p + 0x24, external ? u"PocketNT External Display" : u"PocketNT Display");
        put(p + 0xA4, external ? kExternalMonitorInterface : kMonitorInterface);
        return st::SUCCESS;
    case 3: {  // GET_TARGET_PREFERRED_MODE: the virtual panel advertises only its current mode.
        if (size < 0x50) return st::INVALID_PARAMETER;
        const auto mode = selected.mode;
        *gp<u32>(p + 0x14) = mode.width;
        *gp<u32>(p + 0x18) = mode.height;
        describe_signal(p + 0x20, mode);
        return st::SUCCESS;
    }
    case 6:  // GET_TARGET_BASE_TYPE: what the technology is without wires and docks between
        if (size < 0x18) return st::INVALID_PARAMETER;
        *gp<u32>(p + 0x14) = selected.technology;
        return st::SUCCESS;
    case -7:  // the monitor's name for who keeps settings of it: 260 characters, to us any that stays the same.
              // Windows makes it from the EDID, or without one from the adapter's ids and the target
        if (size < 0x21C) return st::INVALID_PARAMETER;
        std::memset(gp<void>(p + 0x14), 0, 0x21C - 0x14);
        put(p + 0x14, external ? u"NOEDID_1010_4E54_00000000_00000000_1" : u"NOEDID_1010_4E54_00000000_00000000_0");
        return st::SUCCESS;
    case 4:  // GET_ADAPTER_NAME
        if (size < 0x114) return st::INVALID_PARAMETER;
        put(p + 0x14, gpu ? u"\\\\?\\ROOT#PocketNT#0000" : u"\\\\?\\ROOT#BasicRender#0000");
        return st::SUCCESS;
    // To DXGI of the phone's Windows: DISPLAYCONFIG_GET_DISPLAY_INFO, the same adapters and the output. The second
    // is what the window manager asks for; it looks at the mode as well.
    case -2: case -11: {
        if (size < 0x7F0) return st::INVALID_PARAMETER;
        std::memset(gp<void>(p + 0x14), 0, size - 0x14);
        describe_adapters(p, gpu);
        if (*gp<i32>(p + 0x10) < 0) return st::SUCCESS;  // no source: only the adapter is wanted
        // Return the monitor handle and both rectangles from one attachment.
        UserGuard guard;
        if (id >= config.count) return st::INVALID_PARAMETER;
        const auto mode = selected.mode;
        const auto rect = selected.rectangle();
        std::memcpy(gp<void>(p + 0x66C), rect.data(), 16);
        put(p + 0x67C, name);
        *gp<u32>(p + 0x784) = mode.width;
        *gp<u32>(p + 0x788) = mode.height;
        *gp<u32>(p + 0x790) = 60;  // refreshed so often in a second,
        *gp<u32>(p + 0x794) = 1;
        *gp<u32>(p + 0x798) = 1;  // not rotated,
        *gp<u32>(p + 0x79C) = 1;  // line by line
        *gp<u32>(p + 0x7EC) = external ? 4 : 6;  // independently extended, not cloned
        if (config.count == 2) PN_DISPLAY_SAMPLE(24, "extoutput %u %u %u %u", id, mode.width, mode.height, external ? 4u : 6u);
        std::memcpy(gp<void>(p + 0x7A0), gp<void>(p + 0x66C), 16);
        *gp<u64>(p + 0x7B0) = monitor_for_source(id);
        if (display().live.phase == LiveTrial::Target && display().live.manager == getpid())
            PN_DISPLAY_SAMPLE(8, "output %d %u %u %u %llu", int(type), size, mode.width, mode.height,
                              static_cast<unsigned long long>(display().gate.ticket()));
        *gp<u32>(p + 0x7B8) = 8;  // bits per colour
        constexpr u32 kSrgb[] = {655, 338, 307, 614, 154, 61, 320, 337};  // red, green, blue, white: {x, y} / 1024
        std::memcpy(gp<void>(p + 0x7C0), kSrgb, sizeof kSrgb);
        return st::SUCCESS;
    }
    case -21:  // to DXGI: the adapter, first as the one that shows, then as the one that draws
        if (size < 0x808) return st::INVALID_PARAMETER;
        std::memset(gp<void>(p + 0x14), 0, size - 0x14);
        describe_adapters(p, gpu);
        return st::SUCCESS;
    }
    PN_DISPLAY_SAMPLE(12, "unknowninfo %d %u", int(type), size);
    PN_INFO("[dxgk] display info %d (%u bytes) is not known", type, size);
    return st::INVALID_PARAMETER;
}

// D3DKMT_CREATEDEVICE {hAdapter, .., flags@8, hDevice@0xC out, ...}
NTSYS(NtGdiDdDDICreateDevice) {
    u64 p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p))) return st::INVALID_PARAMETER;
    auto o = std::make_shared<Object>();
    o->type = Object::Device;
    *gp<u32>(p + 0xC) = add(o);
    return st::SUCCESS;
}
// What the device still has goes with it. Direct3D relies on that after a loss: it frees nothing of a removed device.
NTSYS(NtGdiDdDDIDestroyDevice) {
    const u32 device = c.arg(0) ? *gp<u32>(c.arg(0)) : 0;
    if (!device || !find(device, Object::Device)) return st::INVALID_PARAMETER;
    {
        UserGuard guard;
        auto& out = display().external;
        if (out.owner_pid == u32(getpid()) && out.owner_device == device)
            out.owner_pid = out.owner_device = out.owner_type = 0;
    }
    std::vector<std::shared_ptr<Object>> left;  // ends after the lock
    std::lock_guard lk(g_mu);
    for (auto it = g_objects.begin(); it != g_objects.end();)
        if (it->first == device || it->second->device == device) left.push_back(std::move(it->second)), it = g_objects.erase(it);
        else ++it;
    if (left.size() > 1) PN_INFO("[dxgk] a device leaves %zu objects", left.size() - 1);
    return st::SUCCESS;
}

// D3DKMT_CREATECONTEXT {hDevice, node, engine, flags, data*, size, hint, hContext@0x20 out, ...}
NTSYS(NtGdiDdDDICreateContext) {
    u64 p = c.arg(0);
    if (!p || !find(*gp<u32>(p), Object::Device)) return st::INVALID_PARAMETER;
    auto o = std::make_shared<Object>();
    o->type = Object::Context;
    o->size = kBuffers;
    o->owned = nt_success(AddressSpace::get().allocate(o->memory, o->size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, {wow::zero_bits()}));
    if (!o->owned) return st::NO_MEMORY;
    *gp<u32>(p + 0x20) = add(o);
    *gp<u64>(p + 0x28) = o->memory;  // commands, allocations, patch locations
    *gp<u32>(p + 0x30) = kCommands;
    *gp<u64>(p + 0x38) = o->memory + kCommands;
    *gp<u32>(p + 0x40) = kAllocations;
    *gp<u64>(p + 0x48) = o->memory + kCommands + kAllocations * 8;
    *gp<u32>(p + 0x50) = kPatches;
    return st::SUCCESS;
}
NTSYS(NtGdiDdDDIDestroyContext) { return c.arg(0) && drop(*gp<u32>(c.arg(0))) ? st::SUCCESS : st::INVALID_PARAMETER; }

// D3DKMT_CREATEALLOCATION {hDevice, hResource, hGlobalShare, runtime data*@0x10, size, driver data*@0x20,
// size@0x28, count@0x2C, infos*@0x30, flags@0x38}; info {hAllocation, memory*@8, data*@0x10, size@0x18, ...}
NTSYS(NtGdiDdDDICreateAllocation) {
    u64 p = c.arg(0);
    if (!p || !find(*gp<u32>(p), Object::Device)) return st::INVALID_PARAMETER;
    u32 n = *gp<u32>(p + 0x2C), flags = *gp<u32>(p + 0x38);
    u64 infos = *gp<u64>(p + 0x30);
    // CreateResource, CreateShared, NonSecure, RestrictSharedAccess, NtSecuritySharing, SwapChainBackBuffer
    if (flags & ~0x457u) PN_INFO("[dxgk] allocation flags %x are not known", flags & ~0x457u);
    std::shared_ptr<Object> resource;
    if (flags & 1) {  // CreateResource
        resource = std::make_shared<Object>();
        resource->type = Object::Resource;
        resource->device = *gp<u32>(p);
    } else if (u32 r = gp<u32>(p)[1]) {
        resource = find(r, Object::Resource);
        if (!resource) return st::INVALID_PARAMETER;
    }
    // To be shared, by NT handles or by a D3DKMT handle that all processes know.
    SharedThing* shared = nullptr;
    if ((flags & 3) == 3) {
        shared = new_texture(*gp<u64>(p + 0x10), *gp<u32>(p + 0x18), *gp<u64>(p + 0x20), *gp<u32>(p + 0x28));
        resource->shared = share(shared);
        if (flags & 0x10) restrict_to_maker(*shared, *gp<u32>(p));
    }
    const u64 generation = display().gate.ticket();
    std::vector<u32> made;
    // Keep only numeric dimensions from completed allocations. Report only
    // after the entire original call succeeds; no payload or pointer logging.
    struct Shape { u32 w, h, format, kind, source; };
    Shape shapes[16]{};
    unsigned shape_count = 0;
    const bool compare_shapes = display_probe_enabled() && display_role(process().image_path) == 1 && dcomp::window_manager();
    for (u32 i = 0; i < n; ++i) {
        u64 a = infos + u64(i) * 0x28, data = *gp<u64>(a + 0x10);
        auto o = std::make_shared<Object>();
        o->type = Object::Allocation;
        o->generation = generation;
        o->device = *gp<u32>(p);
        // Public WDDM allocation packet: VidPnSourceId at +0x1C, flags at +0x20.
        // Read only if available, and never infer an output from a non-primary allocation.
        if (AddressSpace::get().readable(a + 0x1C, 8))
            o->source_id = declared_present_source(*gp<u32>(a + 0x20), *gp<u32>(a + 0x1C));
        if (o->source_id == 1 && display().external.facilities.ready())
            o->generation = display().external.gate.ticket();
        if (data && *gp<u32>(a + 0x18) >= sizeof o->what) std::memcpy(&o->what, gp<void>(data), sizeof o->what);
        // Observe an explicit external primary allocation or external-sized texture
        // independently of the compositor's already-spent primary sample budget.
        // Size alone is not evidence that the texture belongs to the external source.
        const bool ext_observe = display_probe_enabled() && display().external.facilities.ready();
        const auto ext_mode = ext_observe ? display().external.facilities.mode : PanelMode{};
        const bool ext_size = o->what.width && o->what.height &&
            o->what.width == ext_mode.width && o->what.height == ext_mode.height;
        const bool ext_scan = ext_observe && (o->source_id == 1 || ext_size);
        const unsigned source_class = o->source_id <= 1 ? o->source_id : 2u;
        if (ext_scan) PN_DISPLAY_SAMPLE(16, "extscan %u %u %u %u", 1u, source_class, unsigned(ext_size), 0u);
        o->size = o->what.size;
        o->memory = *gp<u64>(a + 8);
        PN_TRACE("    allocation kind %u %ux%u format %u pitch %u: %u bytes", o->what.kind, o->what.width, o->what.height, o->what.format,
                 o->what.pitch, o->what.size);
        if (shared && !o->memory) {
            o->shared = resource->shared;
            o->memory = add_part(*shared, o->generation, o->source_id, o->size ? o->size : 4096, data, *gp<u32>(a + 0x18));
            if (!o->memory) {
                if (ext_scan) PN_DISPLAY_SAMPLE(12, "extscan %u %u %u %u", 1u, source_class, unsigned(ext_size), 2u);
                for (u32 h : made) drop(h);
                return st::NO_MEMORY;
            }
        }
        if (!o->memory) {
            u64 size = o->size ? o->size : 4096;
            o->owned = nt_success(AddressSpace::get().allocate(o->memory, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, {wow::zero_bits()}));
            if (!o->owned) {
                if (ext_scan) PN_DISPLAY_SAMPLE(12, "extscan %u %u %u %u", 1u, source_class, unsigned(ext_size), 2u);
                for (u32 h : made) drop(h);
                return st::NO_MEMORY;
            }
        }
        made.push_back(*gp<u32>(a) = add(o));
        if (ext_scan) PN_DISPLAY_SAMPLE(16, "extscan %u %u %u %u", 1u, source_class, unsigned(ext_size), 1u);
        if (compare_shapes && shape_count < std::size(shapes) && o->what.width && o->what.height &&
                o->what.width <= 3840 && o->what.height <= 3840)
            shapes[shape_count++] = {unsigned(o->what.width), unsigned(o->what.height),
                                     unsigned(o->what.format), unsigned(o->what.kind), o->source_id};
        if (o->what.width && o->what.height) {
            if (display_probe_enabled() && generation > 1) {
                UserGuard guard;
                if (display().live.allocation(generation, getpid(), o->what.width, o->what.height))
                    PN_DISPLAY_SAMPLE(12, "choice %u %u %u %u %llu", o->what.width, o->what.height,
                                      unsigned(o->what.format), flags, static_cast<unsigned long long>(generation));
                else if (display().live.manager == getpid() && generation == display().live.target)
                    PN_DISPLAY_SAMPLE(16, "other %u %u %u %u %llu", o->what.width, o->what.height,
                                      o->what.format, flags, static_cast<unsigned long long>(generation));
            }
            if (o->what.width == 1440 && o->what.height == 2560)
                PN_DISPLAY_SAMPLE(8, "allocation %u %u %u %u %llu", o->what.width, o->what.height, o->what.pitch,
                                  o->what.size, static_cast<unsigned long long>(generation));
            else
                PN_DISPLAY_SAMPLE(8, "allocation %u %u %u %u %llu", o->what.width, o->what.height, o->what.pitch,
                                  o->what.size, static_cast<unsigned long long>(generation));
        }
    }
    if (resource) resource->parts.insert(resource->parts.end(), made.begin(), made.end());
    if (flags & 1) gp<u32>(p)[1] = add(resource);
    if (shared && !(flags & 0x40)) gp<u32>(p)[2] = name_globally(*resource->shared);
    if (compare_shapes && shape_count) {
        UserGuard guard;
        auto& probe = display().probe;
        for (unsigned i = 0; i < shape_count; ++i) {
            const auto& shape = shapes[i];
            if (shape.source != kNoPresentSource) {
                PN_DISPLAY_SAMPLE(8, "sourcealloc %u %u %u %u", shape.source, shape.w, shape.h, shape.format);
                if (display().external.facilities.ready())
                    PN_DISPLAY_SAMPLE(16, "extgfx %u %u %u %u", 0u, shape.source, shape.w, shape.h);
            }
            if (probe.texture(int(shape.w), int(shape.h)))
                PN_INFO("[panel] %lld %d 1 chrometex %u %u %u %u %u", display_probe_ms(), int(getpid()),
                        probe.checkpoints, shape.w, shape.h, shape.format, shape.kind);
        }
    }
    return st::SUCCESS;
}

namespace {
// {hDevice, hResource, handles*, count}: the whole resource, or some allocations
NTSTATUS destroy_allocations(u64 p) {
    if (!p) return st::INVALID_PARAMETER;
    auto release = [](u32 handle) {
        if (display_probe_enabled() && display().gate.ticket() > 1 && display_role(process().image_path) == 1) {
            if (auto a = find(handle, Object::Allocation))
                PN_DISPLAY_SAMPLE(16, "release %u %u %u %llu %llu", a->what.width, a->what.height,
                                  a->what.format, static_cast<unsigned long long>(a->generation),
                                  static_cast<unsigned long long>(display().gate.ticket()));
        }
        drop(handle);
    };
    u32 r = gp<u32>(p)[1], n = *gp<u32>(p + 0x10);
    if (auto o = r ? find(r, Object::Resource) : nullptr) {
        for (u32 h : o->parts) release(h);
        drop(r);
        return st::SUCCESS;
    }
    for (u32 i = 0; i < n; ++i) release(gp<u32>(*gp<u64>(p + 8))[i]);
    return st::SUCCESS;
}
}  // namespace
NTSYS(NtGdiDdDDIDestroyAllocation) { return destroy_allocations(c.arg(0)); }
NTSYS(NtGdiDdDDIDestroyAllocation2) { return destroy_allocations(c.arg(0)); }

// D3DKMT_LOCK {hDevice, hAllocation, .., pages*@0x10, memory@0x18 out, flags}
NTSYS(NtGdiDdDDILock) {
    u64 p = c.arg(0);
    auto o = p ? find(gp<u32>(p)[1], Object::Allocation) : nullptr;
    if (!o) return st::INVALID_PARAMETER;
    const u64 at = o->seen();
    if (!at) return st::NO_MEMORY;
    *gp<u64>(p + 0x18) = at;
    return st::SUCCESS;
}
NTSYS(NtGdiDdDDIUnlock) { return st::SUCCESS; }
// D3DKMT_LOCK2 {hDevice, hAllocation, flags, memory@0x10 out}
NTSYS(NtGdiDdDDILock2) {
    u64 p = c.arg(0);
    auto o = p ? find(gp<u32>(p)[1], Object::Allocation) : nullptr;
    if (!o) return st::INVALID_PARAMETER;
    const u64 at = o->seen();
    if (!at) return st::NO_MEMORY;
    *gp<u64>(p + 0x10) = at;
    return st::SUCCESS;
}
NTSYS(NtGdiDdDDIUnlock2) { return st::SUCCESS; }

// D3DKMT_QUERYVIDEOMEMORYINFO {hProcess, hAdapter, group, budget@0x10, usage, reserved, can be reserved}
NTSYS(NtGdiDdDDIQueryVideoMemoryInfo) {
    u64 p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p + 8))) return st::INVALID_PARAMETER;
    u64 total = u64(sysconf(_SC_PHYS_PAGES)) * 4096 / 2, used = 0;
    {
        std::lock_guard lk(g_mu);
        for (auto& [h, o] : g_objects)
            if (o->type == Object::Allocation) used += o->size;
    }
    bool shared = *gp<u32>(p + 0xC) == 1;  // the adapter has no memory of its own
    gp<u64>(p + 0x10)[0] = shared ? total : 0;
    gp<u64>(p + 0x10)[1] = shared ? used : 0;
    gp<u64>(p + 0x10)[2] = 0;
    gp<u64>(p + 0x10)[3] = shared ? total / 2 : 0;
    return st::SUCCESS;
}

// NtUserHwndQueryRedirectionInfo(hwnd, type, out, size): DXGI, about to show a frame, asks what DWM
// keeps of the window, and then whether there is a DWM at all.
NTSYS(NtUserHwndQueryRedirectionInfo) {
    show_composition(false);
    return 0;
}

// The frame of a flip model swap chain is used up: another one may come, and the program may draw on this
// one's texture again. Direct3D 12 waits for that by a shared fence {value@0x1E0, handle@0x1F8}.
static void frame_done(u64 p) {
    NTSTATUS s;
    if (u64 h = *gp<u64>(p + 0x1F8))
        if (auto o = ref_as<Shared>(h, pn::ObjType::Graphics, s); o && o->thing().kind == SharedThing::Fence) {
            auto f = std::make_shared<Object>();
            f->type = Object::Fence;
            f->shared = o;
            f->memory = reinterpret_cast<u64>(&o->thing().value);
            signal(f, *gp<u64>(p + 0x1E0));
        }
    if (u64 h = *gp<u64>(p + 0x160))
        if (auto sem = ref_as<Semaphore>(h, pn::ObjType::Semaphore, s)) {
            std::lock_guard lk(wait_mutex());
            sem->add(1, nullptr);
        }
}

// A present to DirectComposition. The token at 0x168 {model, ...} says how: 2 is a frame of a swap
// chain {fence value@0x178, surface handle@0x180}, 7 the end of drawing on the surfaces' texture.
static NTSTATUS present_composed(u64 p, u32 flags, const std::shared_ptr<Object>& src, bool rgba) {
    u32 model = *gp<u32>(p + 0x168);
    auto& a = src->what;
    auto f = std::make_shared<Frame>();
    f->width = static_cast<i32>(a.width);
    f->height = static_cast<i32>(a.height);
    if (model == 7) {
        f->source = src;
        f->live = gp<u8>(src->memory);
        f->pitch = a.pitch;
        show_texture(f);
        return st::SUCCESS;
    }
    if (model != 2) {
        PN_INFO("[dxgk] present flags %x with token model %u is not supported", flags, model);
        return st::NOT_SUPPORTED;
    }
    // The program may have drawn only some rectangles {count@0x494, up to 16 of them}; the rest stays as it was.
    std::vector<Rect> parts{{0, 0, f->width, f->height}};
    auto last = shown_frame(*gp<u64>(p + 0x180));
    if (u32 n = *gp<u32>(p + 0x494); n && n <= 16 && last && last->width == f->width && last->height == f->height && !last->pixels.empty()) {
        f->pixels = last->pixels;
        parts.assign(gp<Rect>(p + 0x498), gp<Rect>(p + 0x498) + n);
    } else {
        f->pixels.resize(size_t(a.width) * a.height);
    }
    for (Rect r : parts) {
        r = intersect(r, {0, 0, f->width, f->height});
        for (i32 y = r.top; y < r.bottom; ++y) {
            const u32* in = gp<u32>(src->memory + u64(y) * a.pitch);
            u32* out = f->pixels.data() + size_t(y) * a.width;
            if (!rgba) std::copy(in + r.left, in + std::max(r.left, r.right), out + r.left);
            else
                for (i32 x = r.left; x < r.right; ++x) out[x] = (in[x] & 0xFF00FF00) | (in[x] >> 16 & 0xFF) | (in[x] & 0xFF) << 16;
        }
    }
    f->opaque = a.format == 88;
    if (!show_frame(*gp<u64>(p + 0x180), f)) return st::INVALID_HANDLE;
    frame_done(p);
    return st::SUCCESS;
}

// D3DKMT_PRESENT {hContext, hWindow@8, source@0x10, hSource@0x14, hDestination, colour@0x1C, destination rect@0x20,
// source rect@0x30, sub rects@0x40, rects*@0x48, present count@0x50, interval@0x54, flags@0x58, ..., regions*@0x5A0}
NTSYS(NtGdiDdDDIPresent) {
    u64 p = c.arg(0);
    auto ctx = p ? find(*gp<u32>(p), Object::Context) : nullptr;
    auto src = p ? find(*gp<u32>(p + 0x14), Object::Allocation) : nullptr;
    u32 flags = p ? *gp<u32>(p + 0x58) : 0;
    PN_TRACE("    present to %llx, flags %x, interval %u, %u rects", p ? *gp<u64>(p + 8) : 0, flags, p ? *gp<u32>(p + 0x54) : 0, p ? *gp<u32>(p + 0x40) : 0);
    const bool dock_probe = display_probe_enabled() && dcomp::window_manager() && display().external.facilities.ready();
    const auto dock_present = [&](unsigned stage) {
        // Preserve independent evidence even if primary frames exhaust the
        // ordinary diagnostic budget or the caller is not the compositor.
        if (display_probe_enabled() && display().external.facilities.ready() && stage >= 1 && stage <= 6) {
            const u32 requested = p && AddressSpace::get().readable(p + 0x10, 4)
                ? *gp<u32>(p + 0x10) : 0xffffffffu;
            const u32 allocated = src ? src->source_id : 0xffffffffu;
            if (requested == 1 || allocated == 1) {
                static std::atomic<unsigned> external_remaining[6]{{8u},{8u},{8u},{8u},{8u},{8u}};
                if (display_sample(external_remaining[stage - 1]))
                    logf("[panel] %lld %d %u extscan %u %u %u %u", display_probe_ms(), int(getpid()),
                         display_role(process().image_path), 3u, requested <= 1 ? requested : 2u,
                         allocated <= 1 ? allocated : 2u, stage);
            }
        }
        if (!dock_probe) return;
        // Independent quotas: regular token traffic cannot consume flip/rejection evidence.
        static std::atomic<unsigned> remaining[5]{{8u},{8u},{8u},{8u},{8u}};
        if (stage >= 1 && stage <= 5 && display_sample(remaining[stage - 1]))
            logf("[panel] %lld %d %u extpresententry %u %u %u %u", display_probe_ms(), int(getpid()),
                 display_role(process().image_path), stage, p ? *gp<u32>(p + 0x10) : 0xffffffffu,
                 src ? src->source_id : 0xffffffffu, unsigned(ctx != nullptr));
    };
    dock_present(6); // source-1-only general present entry; primary quota unchanged
    if (ctx && windows_mobile() && *gp<u32>(p + 0x168)) { dock_present(1); return present_token(p, ctx); }
    if (!ctx || !src || !src->memory) { dock_present(2); return st::INVALID_PARAMETER; }
    auto& a = src->what;
    // DXGI formats: B8G8R8A8, B8G8R8X8 and R8G8B8A8, each with their sRGB and typeless kin.
    bool bgra = (a.format >= 87 && a.format <= 88) || (a.format >= 90 && a.format <= 93), rgba = a.format >= 27 && a.format <= 29;
    if (!bgra && !rgba) {
        PN_INFO("[dxgk] a frame of format %u is not supported", a.format);
        return st::NOT_SUPPORTED;
    }
    Rect to = *gp<Rect>(p + 0x20), from = *gp<Rect>(p + 0x30);
    PN_TRACE("    from %d,%d,%d,%d to %d,%d,%d,%d", from.left, from.top, from.right, from.bottom, to.left, to.top, to.right, to.bottom);
    const bool screen_flip = (flags & 4) && !*gp<u64>(p + 8) && !*gp<u32>(p + 0x168);
    const bool external = screen_flip && (*gp<u32>(p + 0x10) == 1 || src->source_id == 1);
    if (external && (*gp<u32>(p + 0x10) != 1 || src->source_id != 1)) { dock_present(3); return st::INVALID_PARAMETER; }
    const u64 submitted = external ? display().external.gate.ticket() : display().gate.ticket();
    const u64 binding = (external ? secondary_binding : primary_binding).serial.load(std::memory_order_acquire);
    if (screen_flip) dock_present(4);
    wait_until_finished(ctx);
    if (screen_flip) dock_present(5);
    if (flags & 4 && !*gp<u64>(p + 8) && !*gp<u32>(p + 0x168)) {  // Flip, without a window or a token: the window manager's
        std::vector<Rect> parts;
        if (u64 list = *gp<u64>(p + 0x48)) parts.assign(gp<Rect>(list), gp<Rect>(list) + *gp<u32>(p + 0x40));
        // PresentRegionsValid: what changed since the last frame, D3DKMT_PRESENT_RGNS {dirty count, rects*@8, move count@0x10,
        // moves*@0x18} at +0x5A0 (in 15254's layout; the sub rects above cover the whole picture then). Only these parts
        // are copied: the frame buffer holds the last frame. With moves, which the window manager does not use, all is.
        if (flags & 0x400000) {
            if (u64 regions = *gp<u64>(p + 0x5A0); regions && !*gp<u32>(regions + 0x10)) {
                u32 n = *gp<u32>(regions);
                u64 rects = *gp<u64>(regions + 8);
                if (n && rects) parts.assign(gp<Rect>(rects), gp<Rect>(rects) + n);
            }
        }
        for (auto& r : parts) PN_TRACE("    part %d,%d,%d,%d", r.left, r.top, r.right, r.bottom);
        if (display_probe_enabled() && dcomp::window_manager()) {
            PN_DISPLAY_SAMPLE(8, "sourceflip %u %u %u %u", *gp<u32>(p + 0x10), src->source_id, a.width, a.height);
            if (display().external.facilities.ready())
                PN_DISPLAY_SAMPLE(16, "extgfx %u %u %u %u", 2u, *gp<u32>(p + 0x10), a.width, a.height);
        }
        const NTSTATUS status = external
            ? flip_external(src.get(), binding, submitted, gp<u8>(src->memory), a.pitch,
                            static_cast<i32>(a.width), static_cast<i32>(a.height), parts, rgba, *gp<u32>(p + 0x50))
            : flip(src.get(), binding, submitted, src->generation, gp<u8>(src->memory), a.pitch,
                   static_cast<i32>(a.width), static_cast<i32>(a.height), parts, rgba, *gp<u32>(p + 0x50));
        if (external && display_probe_enabled() && display().external.facilities.ready())
            PN_DISPLAY_SAMPLE(16, "extscan %u %u %u %u", 4u, 1u, 1u, unsigned(status));
        if (display_probe_enabled() && dcomp::window_manager() && display().external.facilities.ready())
            PN_DISPLAY_SAMPLE(16, "extgfxresult %u %u %u %u", 2u, *gp<u32>(p + 0x10), unsigned(status), 0u);
        if (status != st::SUCCESS) return status;
        frame_done(p);
        return st::SUCCESS;
    }
    if (!(flags & 1) && !*gp<u64>(p + 8)) return present_composed(p, flags, src, rgba);  // not Blt
    UserGuard lock;
    Window* w = window(*gp<u64>(p + 8));
    if (!w) return st::INVALID_PARAMETER;
    if (!(flags & 0x40)) to = Rect{0, 0, w->client().width(), w->client().height()};  // DstRectValid
    if (!(flags & 0x80)) from = Rect{0, 0, static_cast<i32>(a.width), static_cast<i32>(a.height)};  // SrcRectValid
    auto b = std::make_shared<Bitmap>();
    b->width = static_cast<i32>(a.width);
    b->height = static_cast<i32>(a.height);
    b->dib_bits = src->memory;
    b->dib_stride = a.pitch;
    u64 h = window_dc(w, false);
    if (auto d = dc_get(h)) put_frame(*d, to, *b, from, rgba);
    release_dc(h);
    if (!(flags & 1)) frame_done(p);
    return st::SUCCESS;
}

// D3DKMT_GETSCANLINE {hAdapter, source, in the vertical blank:8 @8 out, line@0xC out}: Direct3D 9 asks until
// the picture is where it wants to present. There is no such beam: a clock tells, at 60 pictures a second.
NTSYS(NtGdiDdDDIGetScanLine) {
    u64 p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p))) return st::INVALID_PARAMETER;
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    constexpr u64 kPicture = 1'000'000'000 / 60;
    const auto config = current_display_topology();
    const u32 source = *gp<u32>(p + 4);
    if (source >= config.count) return st::INVALID_PARAMETER;
    u64 height = config.outputs[source].mode.height, blank = height / 24 + 1;
    u64 line = (u64(t.tv_sec) * 1'000'000'000 + u64(t.tv_nsec)) % kPicture * (height + blank) / kPicture;
    *gp<u8>(p + 8) = line >= height;
    *gp<u32>(p + 0xC) = static_cast<u32>(line >= height ? 0 : line);
    return st::SUCCESS;
}

// D3DKMT_CREATEDCFROMMEMORY {memory*, format, width, height, pitch, hdc, colours*, hDc@0x28 out, hBitmap out}
NTSYS(NtGdiDdDDICreateDCFromMemory) {
    u64 p = c.arg(0);
    if (!p || !*gp<u64>(p)) return st::INVALID_PARAMETER;
    u32 format = *gp<u32>(p + 8);
    if (format != 21 && format != 22) {  // A8R8G8B8, X8R8G8B8
        PN_INFO("[dxgk] a DC on format %u is not supported", format);
        return st::INVALID_PARAMETER;
    }
    auto b = std::make_shared<Bitmap>();
    b->width = gp<i32>(p + 0xC)[0];
    b->height = gp<i32>(p + 0xC)[1];
    b->dib_bits = *gp<u64>(p);
    b->dib_stride = gp<u32>(p + 0xC)[2];
    if (b->width <= 0 || b->height <= 0 || b->dib_stride < u32(b->width) * 4) return st::INVALID_PARAMETER;
    *gp<u64>(p + 0x30) = gdi_insert(b);
    *gp<u64>(p + 0x28) = new_dc(b, true)->handle;
    return st::SUCCESS;
}
// {hDc, hBitmap}
NTSYS(NtGdiDdDDIDestroyDCFromMemory) {
    u64 p = c.arg(0);
    if (!p) return st::INVALID_PARAMETER;
    gdi_delete(gp<u64>(p)[0]);
    gdi_delete(gp<u64>(p)[1]);
    return st::SUCCESS;
}

// D3DKMT_RENDER {hContext, offset, length, allocations, patches, commands*@0x18 out, size, list*@0x28 out,
// size, patches*@0x38 out, size, flags@0x44, ...}
NTSYS(NtGdiDdDDIRender) {
    u64 p = c.arg(0);
    auto o = p ? find(*gp<u32>(p), Object::Context) : nullptr;
    if (!o) return st::INVALID_PARAMETER;
    // d3d10warp.dll draws by itself, on threads of its own. What it sends is SYNC {size, start event@8, done event@0x10}:
    // the first is set when it is the turn of these commands, and the context goes on when the program has set the
    // second. Each may be nought. It looks for SYAK in the same place.
    u32* command = gp<u32>(o->memory + gp<u32>(p)[1]);
    if (gp<u32>(p)[2] >= 0x18 && command[0] == 0x434E5953 && command[1] == 0x18) {
        Work w{Work::Commands, {}, {}, nullptr, nullptr};
        NTSTATUS s = st::SUCCESS;
        if (u64 h = *reinterpret_cast<u64*>(command + 2)) w.event = ref_as<pn::Event>(h, pn::ObjType::Event, s);
        if (u64 h = *reinterpret_cast<u64*>(command + 4); h && nt_success(s)) w.done = ref_as<pn::Event>(h, pn::ObjType::Event, s);
        if (!nt_success(s)) return s;
        if (w.done) w.releases = w.done->releases();
        command[0] = 0x4B415953;
        command[1] = 8;
        give(o, std::move(w));
    } else {
        PN_INFO("[dxgk] command %08x (%u bytes) is not known", command[0], gp<u32>(p)[2]);
    }
    *gp<u64>(p + 0x18) = o->memory;
    *gp<u32>(p + 0x20) = kCommands;
    *gp<u64>(p + 0x28) = o->memory + kCommands;
    *gp<u32>(p + 0x30) = kAllocations;
    *gp<u64>(p + 0x38) = o->memory + kCommands + kAllocations * 8;
    *gp<u32>(p + 0x40) = kPatches;
    return st::SUCCESS;
}

// D3DKMT_FLUSHHEAPTRANSITIONS {hAdapter}
NTSYS(NtGdiDdDDIFlushHeapTransitions) { return st::SUCCESS; }
// D3DKMT_MARKDEVICEASERROR {hDevice, reason}: Direct3D gives the device up, most likely because of an answer of ours.
NTSYS(NtGdiDdDDIMarkDeviceAsError) {
    if (!c.arg(0)) return st::INVALID_PARAMETER;
    PN_INFO("[dxgk] a program gives its device up, reason %u", gp<u32>(c.arg(0))[1]);
    return st::SUCCESS;
}

// D3DKMT_GETDEVICESTATE {hDevice, type, state}
NTSYS(NtGdiDdDDIGetDeviceState) {
    u64 p = c.arg(0);
    if (!p || !find(*gp<u32>(p), Object::Device)) return st::INVALID_PARAMETER;
    switch (gp<u32>(p)[1]) {
    case 1: gp<u32>(p)[2] = 1; return st::SUCCESS;  // execution: active
    case 3: gp<u32>(p)[2] = 0; return st::SUCCESS;  // reset: none happened
    case 4: return flip_statistics(p + 8) ? st::SUCCESS : st::INVALID_PARAMETER;
    case 6: if (*gp<u32>(p + 8) >= current_display_topology().count) return st::INVALID_PARAMETER;
        *gp<u8>(p + 0xC) = 0; return st::SUCCESS;  // synchronous presents
    }
    PN_INFO("[dxgk] device state %u is not known", gp<u32>(p)[1]);
    return st::INVALID_PARAMETER;
}

constexpr u32 kEscapeHeadMountedDisplays = 1032;

// D3DKMT_ESCAPE {hAdapter, hDevice, type, flags, data*, size, hContext}: what d3d10warp.dll tells its
// kernel half, BasicRender.sys:
//   0 {device@8, status page*@0x10, its size@0x18, 1@0x1C out, 0@0x20 out, ..., flags@0x30}  a device's start
//   1 {node@4 out, engines@8 out}  where to put a context
//   3 {2 out}  the version of all this
// and one of win32k's own, which dxgi.dll sends whenever it describes an adapter (SAdapterDesc):
//   type 1032 {adapter LUID, count@8 out, ids@0xC[16]}, hAdapter 0  the head-mounted displays on it (the name is from
//   d3dkmthk's numbering as remembered, the layout from dxgi's code): none on a phone
NTSYS(NtGdiDdDDIEscape) {
    u64 p = c.arg(0);
    if (!p) return st::INVALID_PARAMETER;
    u64 data = *gp<u64>(p + 0x10);
    u32 size = *gp<u32>(p + 0x18), code = gp<u32>(p)[2] == 0 && data && size >= 4 ? *gp<u32>(data) : ~0u;
    // pntd3d.dll names its adapter with a number of its own, whichever adapter it was loaded for.
    if (*gp<u32>(p) == kGpu && (two_adapters() || chosen_for_gpu()) && code == ::gpu::Escape::kMagic && size >= sizeof(::gpu::Escape))
        return gpu_escape(*gp<::gpu::Escape>(data));
    u32* d = gp<u32>(data);
    if (gp<u32>(p)[2] == kEscapeHeadMountedDisplays) {
        if (!data || size < 12) return st::INVALID_PARAMETER;
        d[2] = 0;
        return st::SUCCESS;
    }
    switch (code) {
    case 0:
        if (size != 0x38 || !find(gp<u32>(p)[1], Object::Device)) return st::INVALID_PARAMETER;
        d[7] = 1;
        d[8] = 0;
        return st::SUCCESS;
    case 1:
        if (size != 0x10) return st::INVALID_PARAMETER;
        d[1] = 0;
        d[2] = 1;
        return st::SUCCESS;
    case 3:
        if (size != 8) return st::INVALID_PARAMETER;
        d[1] = 2;
        return st::SUCCESS;
    }
    PN_INFO("[dxgk] escape type %u code %x, %u bytes, is not known", gp<u32>(p)[2], code, size);
    return st::NOT_SUPPORTED;
}

// D3DKMT_ISFEATUREENABLED {hAdapter, FeatureId, Result {Version:16, flags:16}}
NTSYS(NtDxgkIsFeatureEnabled) {
    if (!c.arg(0)) return st::INVALID_PARAMETER;
    *gp<u32>(c.arg(0) + 8) = 0;
    return st::SUCCESS;
}

// D3DKMT_GETPROPERTIES / SETPROPERTIES: what the video memory manager is told of processes
NTSYS(NtDxgkGetProperties) { return st::NOT_SUPPORTED; }
NTSYS(NtDxgkSetProperties) { return st::NOT_SUPPORTED; }

NTSYS(NtGdiDdDDISetProcessDeviceRemovalSupport) { return st::SUCCESS; }
NTSYS(NtGdiDdDDISetProcessSchedulingPriorityClass) { return st::SUCCESS; }  // WARP's threads are not the GPU's
// What the process state manager (PsmServiceExtHost.dll) asks and does when an app changes its state. Nobody can offer
// memory here (NtGdiDdDDIOfferAllocations is not implemented), so there is never any to take away.
// D3DKMT_QUERYPROCESSOFFERINFO {size, process@8, uniqueness@0x10, bytes that can be taken@0x18}
NTSYS(NtGdiDdDDIQueryProcessOfferInfo) {
    const u64 p = c.arg(0);
    if (!p || *gp<u32>(p) != 0x20) return st::INVALID_PARAMETER;
    *gp<u64>(p + 0x10) = *gp<u64>(p + 0x18) = 0;
    return st::SUCCESS;
}
// D3DKMT_TRIMPROCESSCOMMITMENT {size, process@8, flags@0x10, bytes wanted@0x18, bytes taken@0x20}
NTSYS(NtGdiDdDDITrimProcessCommitment) {
    const u64 p = c.arg(0);
    if (!p || *gp<u32>(p) != 0x28) return st::INVALID_PARAMETER;
    *gp<u64>(p + 0x20) = 0;
    return st::SUCCESS;
}

}  // namespace pn::win32k
