// The display as the graphics kernel offers it to the window manager: one source with one picture, which a present
// with the flag Flip changes, and a vertical blank 60 times a second.
//
// There is no picture to exchange: the frame buffer is the one that the app shows (host.hpp). A flip copies the parts
// that are new, so that the buffer it came from is free again when the present returns.
#include <errno.h>
#include <sys/mman.h>
#include <sys/resource.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdlib>
#include <mutex>
#include <thread>

#include "../boot.hpp"
#include "../dcomp/driver.hpp"
#include "../log.hpp"
#include "../display_probe.hpp"
#include "../debug.hpp"
#include "../uix_boot_metrics.hpp"
#include "../vm.hpp"
#include "../syscall.hpp"
#include "draw.hpp"
#include "dxgk.hpp"
#include "host.hpp"
#include "panel_mode.hpp"
#include "panel.hpp"
#include "session.hpp"
#include "win32k.hpp"
#include "window.hpp"

namespace pn::win32k {

using namespace dxgk;
PrimaryBinding<dxgk::Object> dxgk::primary_binding;
PrimaryBinding<dxgk::Object> dxgk::secondary_binding;

namespace {

u32* frame_buffer() {
    static u8* at = [] {
        void* p = mmap(nullptr, kFrameSize, PROT_READ | PROT_WRITE, MAP_SHARED, kFrameFd, 0);
        if (p == MAP_FAILED) fatal("cannot map the frame buffer");
        return static_cast<u8*>(p);
    }();
    return reinterpret_cast<u32*>(at + kFrameHeader);
}

// The refreshes of the display are counted by the performance counter: 60 a second, number n at time_of(n).
constexpr u64 kSecond = 10'000'000, kRate = 60;
u32 refresh_at(u64 t) { return static_cast<u32>(t * kRate / kSecond); }
u64 time_of(u64 n) { return (n * kSecond + kRate - 1) / kRate; }

// The vertical blank as an event of this process. The window manager says with SetSyncRefreshCountWaitTarget for which
// refresh it waits, and is woken at that one. Until it does so for the first time there is an event for each.
struct Clock {
    std::mutex mu;
    std::condition_variable cv;
    std::shared_ptr<pn::Event> event = std::make_shared<pn::Event>(false, false);
    u32 target = 0;
    bool targets = false, waited_for = true;

    // From here on under mu.
    // Flips that wait for their refresh, and the last one that had it: {present count, refresh, time}.
    struct Shown {
        u32 count = 0, refresh = 0;
        u64 time = 0;
    } shown;
    std::vector<Shown> coming;
    void go_on(u32 now) {
        while (!coming.empty() && static_cast<i32>(now - coming.front().refresh) >= 0) {
            shown = coming.front();
            coming.erase(coming.begin());
        }
    }

    [[noreturn]] void run() {
        block_signals();
        std::unique_lock lk(mu);
        for (;;) {
            if (!waited_for) {
                cv.wait(lk);
                continue;
            }
            u64 now = interrupt_time_100ns();
            u32 refresh = refresh_at(now), wanted = targets ? target : refresh + 1;
            if (targets && static_cast<i32>(refresh - wanted) >= 0) {
                waited_for = false;
                lk.unlock();
                {
                    std::lock_guard all_waits(wait_mutex());
                    event->set(true);
                }
                lk.lock();
                continue;
            }
            u64 at = time_of(now * kRate / kSecond + (wanted - refresh));
            bool changed = cv.wait_for(lk, std::chrono::nanoseconds((at - now) * 100)) == std::cv_status::no_timeout;
            if (targets || changed) continue;
            lk.unlock();
            {
                std::lock_guard all_waits(wait_mutex());
                event->set(true);
            }
            lk.lock();
        }
    }
};
Clock& display_clock(unsigned source = 0) {
    auto make = [] {
        auto* c = new Clock;
        std::thread([c] { c->run(); }).detach();
        return c;
    };
    if (source == 1) {
        static Clock* secondary = make();
        return *secondary;
    }
    static Clock* primary = make();
    return *primary;
}

void queue_present(unsigned source, u32 count) {
    auto& c = display_clock(source);
    std::lock_guard lk(c.mu);
    const u64 now = interrupt_time_100ns();
    c.go_on(refresh_at(now));
    c.coming.push_back({count, refresh_at(now) + 1, time_of(now * kRate / kSecond + 1)});
}
bool valid_source(u32 source) {
    return source < current_display_topology().count;
}

// POCKETNT_FLIPSTATS=1: every two seconds a line about the flips of that time, for measuring what composing costs:
// how many, the time between them, how many pixels changed, the time copying took, and the processor time of the whole
// process (all threads: the compositor and WARP).
struct FlipStats {
    bool on = std::getenv("POCKETNT_FLIPSTATS") != nullptr;
    std::mutex mu;
    u64 begin = 0, last = 0, longest = 0, copying = 0, pixels = 0, cpu = 0;
    u64 waiting = 0, holding = 0;
    u32 n = 0;
    static u64 cpu_now() {
        rusage u{};
        getrusage(RUSAGE_SELF, &u);
        return (u64(u.ru_utime.tv_sec) + u64(u.ru_stime.tv_sec)) * 1000000 + u64(u.ru_utime.tv_usec) + u64(u.ru_stime.tv_usec);
    }
    void add(u64 queued, u64 acquired, u64 start, u64 released, u64 end, u64 changed, size_t parts, Rect all) {
        std::lock_guard lk(mu);
        if (!begin) {
            begin = last = end;
            cpu = cpu_now();
            return;
        }
        ++n;
        longest = std::max(longest, end - last);
        last = end;
        waiting += acquired - queued;
        holding += released - acquired;
        copying += released - start;
        pixels += changed;
        if (end - begin < 2 * kSecond) return;
        u64 c = cpu_now(), span = end - begin;
        logf("[scanout] %.1f s: %u flips (%.1f/s), %.1f ms apart on average, at most %.1f ms; %.2f Mpixels changed and %.2f ms "
             "copying per flip; processor %.0f%% (%.1f ms per flip); the last flip %zu parts in %d,%d,%d,%d",
             span / 1e7, n, n * 1e7 / span, span / 1e4 / n, longest / 1e4, pixels / 1e6 / n, copying / 1e4 / n,
             (c - cpu) * 100.0 / (span / 10.0), (c - cpu) / 1e3 / n, parts, all.left, all.top, all.right, all.bottom);
        logf("[scanout] UserGuard mean wait %.3f ms, held %.3f ms per successful flip", waiting / 1e4 / n, holding / 1e4 / n);
        waiting = holding = 0;
        begin = end, cpu = c, n = 0, longest = copying = pixels = 0;
    }
};
FlipStats& flip_stats() {
    static FlipStats s;
    return s;
}

}  // namespace

// Source 1 owns a disjoint frame plane; never fall back to source 0.
NTSTATUS flip_external(const dxgk::Object* allocation, u64 binding, u64 submitted, const u8* pixels,
                       u32 pitch, i32 w, i32 h, const std::vector<Rect>& parts, bool rgba, u32 count) {
    UserGuard guard;
    auto& out = display().external;
    if (!out.facilities.ready() || !dcomp::window_manager() || !allocation ||
        allocation->source_id != 1 || w <= 0 || h <= 0 ||
        (out.owner_pid && (out.owner_pid != u32(getpid()) || out.owner_device != allocation->device))) return st::INVALID_PARAMETER;
    const auto mode = out.facilities.mode;
    const auto& a = allocation->what;
    const PrimaryMode primary{allocation->generation, allocation->size, allocation->device,
                              a.width, a.height, a.pitch, a.format};
    if (!secondary_binding.stock_source(binding, primary, out.gate.confirmed, out.gate.ticket(),
                                        static_cast<i32>(mode.width), static_cast<i32>(mode.height)))
        return st::INVALID_PARAMETER;
    const auto bytes = out.facilities.pixel_bytes();
    // Geometry is immutable for this experimental secondary session.
    static u8* frame = nullptr;
    if (!frame) {
        void* p = mmap(nullptr, kFrameHeader + bytes, PROT_READ | PROT_WRITE, MAP_SHARED, kExternalFrameFd, 0);
        if (p == MAP_FAILED) return st::INVALID_PARAMETER;
        frame = static_cast<u8*>(p);
    }
    const Rect bounds{0, 0, w, h};
    const bool full = parts.empty() || (parts.size() == 1 && parts[0].left == 0 && parts[0].top == 0 &&
                                        parts[0].right == w && parts[0].bottom == h);
    Rect dirty;
    static std::atomic<unsigned> content_samples{8};
    const bool sample_content = display_probe_enabled() && display_sample(content_samples);
    bool source_rgb = false, whole_copy = false;
    auto copy = [&](Rect r) {
        r = intersect(r, bounds);
        if (!copy_output_rect(reinterpret_cast<u32*>(frame + kFrameHeader), bytes,
                              reinterpret_cast<const u32*>(pixels), allocation->size, pitch, mode,
                              {r.left, r.top, r.right, r.bottom}, rgba)) return false;
        if (sample_content && !source_rgb)
            source_rgb = plane_has_rgb(reinterpret_cast<const u32*>(pixels), allocation->size, pitch, mode,
                                       {r.left, r.top, r.right, r.bottom});
        dirty = unite(dirty, r);
        return true;
    };
    if (!out.gate.present(submitted, allocation->generation, w, h, int(mode.width), int(mode.height), full,
                          [&](bool whole) {
                              if (whole) { whole_copy = true; return copy(bounds); }
                              bool changed = false;
                              for (auto r : parts) changed |= copy(r);
                              return changed;
                          })) return st::INVALID_PARAMETER;
    out.dirty = unite(out.dirty, dirty);
    ++out.flips;
    if (sample_content) {
        const bool output_rgb = plane_has_rgb(reinterpret_cast<const u32*>(frame + kFrameHeader), bytes,
                                              mode.width * 4, mode, {0, 0, int(mode.width), int(mode.height)});
        logf("[panel] %lld %d %u extcontent %u %u %u %u", display_probe_ms(), int(getpid()),
             display_role(process().image_path), out.flips.load(), unsigned(whole_copy), unsigned(source_rgb),
             unsigned(output_rgb));
    }
    reinterpret_cast<std::atomic<u64>*>(frame + 16)->fetch_add(1, std::memory_order_release);
    display().ev.notify_all();
    queue_present(1, count);
    PN_DISPLAY_SAMPLE(8, "externalpresent %u %u %u %llu", mode.width, mode.height, out.flips.load(),
                      static_cast<unsigned long long>(out.gate.confirmed));
    return st::SUCCESS;
}

NTSTATUS flip(const dxgk::Object* allocation, u64 binding, u64 submitted, u64 generation, const u8* pixels, u32 pitch, i32 w, i32 h, const std::vector<Rect>& parts, bool rgba, u32 count) {
    const bool measure = flip_stats().on;
    const u64 queued = measure ? interrupt_time_100ns() : 0;
    u64 acquired = 0, started = 0, changed = 0;
    Rect all;
    {
        // The host can change the screen dimensions and row stride under this same lock.
        // Validate, copy and publish dirty regions as one operation so an old-sized
        // present cannot write into a newly arranged framebuffer.
        UserGuard g;
        if (measure) acquired = interrupt_time_100ns();
        auto& gate = display().gate;
        if (display_probe_enabled() && dcomp::window_manager()) {
            if (gate.blocked())
                PN_DISPLAY_SAMPLE(16, "source %d %d %d %llu %llu", w, h, int(primary_binding.matches(binding, allocation)),
                                  static_cast<unsigned long long>(generation), static_cast<unsigned long long>(submitted));
            else if (gate.ticket() == 1)
                PN_DISPLAY_SAMPLE(4, "source %d %d %d %llu %llu", w, h, int(primary_binding.matches(binding, allocation)),
                                  static_cast<unsigned long long>(generation), static_cast<unsigned long long>(submitted));
        }
        // On a live Mobile switch, only the registered compositor's selected
        // primary can confirm a mode. Keep startup and normal flip chains intact.
        bool retained = false;
        if (windows_mobile() && gate.pending()) {
            switch (primary_binding.check(dcomp::window_manager(), gate.expired(now_ms()), gate.confirmed,
                                          gate.ticket(), generation, binding, allocation)) {
            case Transition::Requery:
                if (allocation && display().live.retain(gate, getpid(), submitted, generation, w, h, now_ms())) {
                    const auto& a = allocation->what;
                    const PrimaryMode old{generation, allocation->size, allocation->device,
                                          a.width, a.height, a.pitch, a.format};
                    if (primary_binding.stock_source(binding, old, gate.confirmed, gate.ticket(), w, h)) {
                        retained = true;
                        break;
                    }
                }
                if (gate.reported != gate.ticket()) {
                    gate.reported = gate.ticket();
                    PN_DISPLAY_SAMPLE(16, "requery %llu %llu", static_cast<unsigned long long>(generation),
                                      static_cast<unsigned long long>(gate.ticket()));
                    PN_INFO("[display] present mode changed generation %llu", static_cast<unsigned long long>(gate.reported));
                }
                return kPresentModeChanged;
            case Transition::Reject: return st::INVALID_PARAMETER;
            case Transition::Copy: break;
            }
        }
        const bool recovering = gate.awaiting_copy;
        if (recovering) {
            if (!allocation || !dcomp::window_manager() || display().live.manager != getpid() ||
                gate.expired(now_ms())) return st::INVALID_PARAMETER;
            const auto& a = allocation->what;
            const PrimaryMode source{generation, allocation->size, allocation->device,
                                     a.width, a.height, a.pitch, a.format};
            if (!primary_binding.stock_source(binding, source, gate.confirmed, gate.ticket(), screen_w(), screen_h()))
                return st::INVALID_PARAMETER;
        }
        const auto previous = gate.marker;
        const Rect bounds{0, 0, w, h};
        const bool full = parts.empty() || (parts.size() == 1 && parts[0].left == 0 && parts[0].top == 0 &&
                                           parts[0].right == w && parts[0].bottom == h);
        // A matched checkpoint samples actual copy geometry, not content.
        // No work on the ordinary path, stale source, or rejected copy.
        const bool damage_probe = display_probe_enabled() && dcomp::window_manager() &&
                                  display().probe.checkpoints && display().probe.damage.samples < 16 && !retained;
        std::uint32_t damage = 0;
        auto transfer = [&](bool whole) {
            u32* to = frame_buffer();
            started = flip_stats().on ? interrupt_time_100ns() : 0;
            auto copy = [&](Rect r) {
                r = intersect(r, Rect{0, 0, w, h});
                if (r.empty()) return;
                all = unite(all, r);
                if (damage_probe) damage |= damage_grid(w, h, r.left, r.top, r.right, r.bottom);
                changed += u64(r.right - r.left) * u64(r.bottom - r.top);
                for (i32 y = r.top; y < r.bottom; ++y) {
                    const u32* in = reinterpret_cast<const u32*>(pixels + u64(y) * pitch);
                    u32* out = to + size_t(y) * size_t(w);
                    if (!rgba) std::copy(in + r.left, in + r.right, out + r.left);
                    else
                        for (i32 x = r.left; x < r.right; ++x) out[x] = (in[x] & 0xFF00FF00) | (in[x] >> 16 & 0xFF) | (in[x] & 0xFF) << 16;
                }
            };
            if (whole) copy(bounds);
            else for (Rect r : parts) copy(r);
            return !all.empty();
        };
        // Until the first target copy, the mapped frame still has the
        // confirmed stride. Never credit a stock flip to the new mode.
        if (retained) {
            if (!transfer(full)) return st::INVALID_PARAMETER;
            PN_DISPLAY_SAMPLE(3, "retained %d %d %llu %llu", w, h, static_cast<unsigned long long>(generation),
                              static_cast<unsigned long long>(submitted));
        } else if (!gate.present(submitted, generation, w, h, screen_w(), screen_h(), full, transfer)) {
            return st::INVALID_PARAMETER;
        }
        display().dirty = unite(display().dirty, all);
        ++display().flips;
        if (display_probe_enabled() && dcomp::window_manager()) {
            auto& d = display();
            d.probe.copied(getpid(), generation, full, g_config.build);
            if (damage_probe && d.probe.damage.observe(w, h, damage))
                PN_INFO("[panel] %lld %d 1 damage %u %d %d %u %u", display_probe_ms(), int(getpid()),
                        d.probe.checkpoints, w, h, damage, d.probe.damage.covered);
            if (recovering)
                PN_DISPLAY_SAMPLE(2, "resumed %d %d %llu %llu", w, h, static_cast<unsigned long long>(generation),
                                  static_cast<unsigned long long>(gate.ticket()));
            if (full && !d.notice.last) d.notice.establish(g_config.build, true, gate.ticket());
            if (full && previous && previous != gate.marker)
                PN_DISPLAY_SAMPLE(16, "commit %d %d %llu %llu %llu", w, h, static_cast<unsigned long long>(generation),
                                  static_cast<unsigned long long>(gate.marker), static_cast<unsigned long long>(gate.ticket()));
        }
        if (full)
            PN_DISPLAY_SAMPLE(3, "full %d %d %u %llu %d", w, h, pitch, static_cast<unsigned long long>(generation),
                              int(dcomp::window_manager()));
        else
            PN_DISPLAY_SAMPLE(1, "partial %d %d %u %llu %d", w, h, pitch, static_cast<unsigned long long>(generation),
                              int(dcomp::window_manager()));
        if (previous != gate.marker)
            PN_INFO("[display] full present %dx%d generation %llu marker %llu", w, h,
                    static_cast<unsigned long long>(generation), static_cast<unsigned long long>(gate.marker));
    }
    const u64 released = measure ? interrupt_time_100ns() : 0;
    display().ev.notify_all();
    if (started) flip_stats().add(queued, acquired, started, released, interrupt_time_100ns(), changed, parts.size(), all);
    queue_present(0, count);
    return st::SUCCESS;
}

// D3DKMT_DEVICEPRESENT_STATE_DWM {source, present count@8, its refresh@0xC, its time@0x10, last refresh@0x18, its time@0x20,
// a duration of its own@0x28}
bool flip_statistics(u64 at) {
    const auto source = *gp<u32>(at);
    if (!valid_source(source)) return false;
    auto& c = display_clock(source);
    std::lock_guard lk(c.mu);
    u64 now = interrupt_time_100ns();
    u32 refresh = refresh_at(now);
    c.go_on(refresh);
    *gp<u32>(at + 8) = c.shown.count;
    *gp<u32>(at + 0xC) = c.shown.refresh;
    *gp<u64>(at + 0x10) = c.shown.time;
    *gp<u32>(at + 0x18) = refresh;
    *gp<u64>(at + 0x20) = time_of(now * kRate / kSecond);
    *gp<u32>(at + 0x28) = 0;
    return true;
}

// D3DKMT_GETVERTICALBLANKEVENT {hAdapter, hDevice, source, event*@0x10}
NTSYS(NtGdiDdDDIGetDWMVerticalBlankEvent) {
    u64 p = c.arg(0);
    if (!p || !*gp<u64>(p + 0x10) || !is_adapter(*gp<u32>(p))) return st::INVALID_PARAMETER;
    const auto source = *gp<u32>(p + 8);
    if (!valid_source(source)) return st::INVALID_PARAMETER;
    *gp<u64>(*gp<u64>(p + 0x10)) = handles().insert(display_clock(source).event, 0x1F0003);
    return st::SUCCESS;
}
// D3DKMT_WAITFORVERTICALBLANKEVENT {hAdapter, hDevice, source}: returns at the next refresh. An app that has a thread for
// its frames waits like this (IDXGIOutput::WaitForVBlank).
NTSYS(NtGdiDdDDIWaitForVerticalBlankEvent) {
    const u64 p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p))) return st::INVALID_PARAMETER;
    if (!valid_source(*gp<u32>(p + 8))) return st::INVALID_PARAMETER;
    const u64 now = interrupt_time_100ns();
    std::this_thread::sleep_for(std::chrono::nanoseconds((time_of(now * kRate / kSecond + 1) - now) * 100));
    return st::SUCCESS;
}
// D3DKMT_SETSYNCREFRESHCOUNTWAITTARGET {hAdapter, hDevice, source, refresh}
NTSYS(NtGdiDdDDISetSyncRefreshCountWaitTarget) {
    u64 p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p))) return st::INVALID_PARAMETER;
    const auto source = *gp<u32>(p + 8);
    if (!valid_source(source)) return st::INVALID_PARAMETER;
    auto& k = display_clock(source);
    {
        std::lock_guard all_waits(wait_mutex());
        k.event->set(false);  // left from a refresh before
    }
    {
        std::lock_guard lk(k.mu);
        k.target = *gp<u32>(p + 0xC);
        k.targets = k.waited_for = true;
    }
    k.cv.notify_one();
    return st::SUCCESS;
}

// D3DKMT_SETVIDPNSOURCEOWNER {hDevice, types*, sources*, count}, D3DKMT_CHECKVIDPNEXCLUSIVEOWNERSHIP {hAdapter, source}
// and D3DKMT_CHECKMONITORPOWERSTATE {hAdapter, source}. The window manager is the only one who takes the display, and
// the display is always on.
static NTSTATUS for_device(u64 p) { return p && find(*gp<u32>(p), Object::Device) ? st::SUCCESS : st::INVALID_PARAMETER; }
static NTSTATUS source_owner(u64 p) {
    if (!p || !find(*gp<u32>(p), Object::Device)) return st::INVALID_PARAMETER;
    UserGuard guard;
    auto& out = display().external;
    if (!out.facilities.ready()) return st::SUCCESS;  // unchanged one-source ABI
    if (out.owner_pid && ::kill(static_cast<pid_t>(out.owner_pid), 0) < 0 && errno == ESRCH)
        out.owner_pid = out.owner_device = out.owner_type = 0;
    if (!AddressSpace::get().readable(p, 28)) return st::INVALID_PARAMETER;
    const u32 device = *gp<u32>(p), count = *gp<u32>(p + 0x18);
    const auto pid = u32(getpid());
    auto same = [&] { return out.owner_pid == pid && out.owner_device == device; };
    if (!count) {
        if (same()) out.owner_pid = out.owner_device = out.owner_type = 0;
        PN_DISPLAY_SAMPLE(16, "extowner %u %u %u %u", 0u, 0u, 0u, out.owner_type);
        return st::SUCCESS;
    }
    const auto types = *gp<u64>(p + 8), sources = *gp<u64>(p + 0x10);
    if (count > 2 || !types || !sources ||
        !AddressSpace::get().readable(types, count * 4) || !AddressSpace::get().readable(sources, count * 4))
        return st::INVALID_PARAMETER;
    unsigned seen = 0;
    const auto result = [&](NTSTATUS status) {
        if (seen & 2u) PN_DISPLAY_SAMPLE(12, "extscan %u %u %u %u", 5u, count, seen, unsigned(status));
        PN_DISPLAY_SAMPLE(16, "extowner %u %u %u %u", unsigned(status), count, seen, out.owner_type);
        return status;
    };
    for (unsigned i = 0; i < count; ++i) {
        const auto source = gp<u32>(sources)[i], type = gp<u32>(types)[i];
        if (source > 1 || type > 4 || (seen & (1u << source))) return result(st::INVALID_PARAMETER);
        seen |= 1u << source;
        if (source == 1 && type && !dcomp::window_manager()) return result(st::ACCESS_DENIED);
        if (source == 1 && out.owner_pid && !same() && type) return result(0xC01E0342u); // source in use
    }
    for (unsigned i = 0; i < count; ++i) if (gp<u32>(sources)[i] == 1) {
        const auto type = gp<u32>(types)[i];
        if (type) {
            out.owner_pid = pid; out.owner_device = device; out.owner_type = type;
        } else if (same()) out.owner_pid = out.owner_device = out.owner_type = 0;
    }
    return result(st::SUCCESS);
}
NTSYS(NtGdiDdDDISetVidPnSourceOwner) { return source_owner(c.arg(0)); }
NTSYS(NtGdiDdDDISetVidPnSourceOwner1) { return source_owner(c.arg(0)); }
// D3DKMT_SETDISPLAYMODE {hDevice, primary allocation, ...}: there is one mode (NtUserEnumDisplaySettings).
NTSYS(NtGdiDdDDISetDisplayMode) {
    const u64 p = c.arg(0);
    if (!p) return st::INVALID_PARAMETER;
    const u32 device = *gp<u32>(p);
    if (!find(device, Object::Device)) return st::INVALID_PARAMETER;
    auto primary = find(*gp<u32>(p + 4), Object::Allocation);
    UserGuard guard;
    auto& gate = display().gate;
    if (display_probe_enabled() && dcomp::window_manager() && display().external.facilities.ready())
        PN_DISPLAY_SAMPLE(16, "extmodeentry %u %u %u %u", 0u, primary ? primary->source_id : 0xffffffffu,
            unsigned(primary && primary->memory), unsigned(display().external.owner_pid != 0));
    if (display_probe_enabled() && dcomp::window_manager() && display().external.facilities.ready() && primary)
        PN_DISPLAY_SAMPLE(16, "extgfx %u %u %u %u", 1u, primary->source_id, primary->what.width, primary->what.height);
    if (primary && primary->source_id == 1) {
        auto& out = display().external;
        const bool external_probe = display_probe_enabled() && out.facilities.ready();
        if (external_probe)
            PN_DISPLAY_SAMPLE(16, "extscan %u %u %u %u", 2u, 1u, unsigned(primary->memory != 0), 0u);
        if (!out.facilities.ready() || !dcomp::window_manager() || !primary->memory ||
            (out.owner_pid && (out.owner_pid != u32(getpid()) || out.owner_device != device))) {
            if (display_probe_enabled() && dcomp::window_manager() && out.facilities.ready())
                PN_DISPLAY_SAMPLE(16, "extmodeentry %u %u %u %u", 1u, primary->source_id, unsigned(primary->memory != 0), unsigned(out.owner_pid != 0));
            if (external_probe) PN_DISPLAY_SAMPLE(12, "extscan %u %u %u %u", 6u, 1u, 1u, unsigned(st::INVALID_PARAMETER));
            return st::INVALID_PARAMETER;
        }
        const auto& a = primary->what;
        const auto size = out.facilities.mode;
        const PrimaryMode mode{primary->generation, primary->size, primary->device,
                               a.width, a.height, a.pitch, a.format};
        const auto status = secondary_binding.bind(primary, mode, out.gate.ticket(), device, int(size.width), int(size.height))
            ? st::SUCCESS : st::INVALID_PARAMETER;
        if (external_probe) PN_DISPLAY_SAMPLE(16, "extscan %u %u %u %u", 6u, 1u, 0u, unsigned(status));
        PN_DISPLAY_SAMPLE(16, "extgfxresult %u %u %u %u", 1u, 1u, unsigned(status), 0u);
        return status;
    }
    // Preserve the legacy one-mode path outside a live switch. Some callers
    // have no scanout allocation (e.g. adapter setup).
    const bool switching = windows_mobile() && gate.blocked();
    if (switching && !dcomp::window_manager()) return st::ACCESS_DENIED;
    if (switching && gate.expired(now_ms())) return st::INVALID_PARAMETER;
    if (display_probe_enabled() && dcomp::window_manager()) {
        // Registered compositor only: compare first selection with live mode
        // change. The existing allocation validation and return are unchanged.
        static std::atomic<unsigned> samples{12}, live_samples{8};
        if (display_sample(switching ? live_samples : samples)) {
            const auto who = uix_boot::graphics_callers(callers_of(*c.uc));
            PN_INFO("[panel] %lld %d 1 modecaller 1 %u %u %u %llu",
                    display_probe_ms(), int(getpid()), who.first, who.second, who.seen,
                    static_cast<unsigned long long>(gate.ticket()));
            if (AddressSpace::get().readable(p, 24))
                PN_INFO("[panel] %lld %d 1 modeargs %u %u %u %u %llu",
                        display_probe_ms(), int(getpid()),
                        primary ? unsigned(primary->what.width) : 0u,
                        primary ? unsigned(primary->what.height) : 0u,
                        *gp<u32>(p + 8), *gp<u32>(p + 12),
                        static_cast<unsigned long long>(gate.ticket()));
        }
    }
    if (primary && primary->memory) {
        const auto& a = primary->what;
        const PrimaryMode mode{primary->generation, primary->size, primary->device,
                               a.width, a.height, a.pitch, a.format};
        auto& d = display();
        if (switching) {
            PN_DISPLAY_SAMPLE(16, "candidate %d %d %d %llu %llu",
                              int(primary_binding.selected.lock() == primary), int(bool(primary->shared)),
                              int(primary->device == device), static_cast<unsigned long long>(mode.generation),
                              static_cast<unsigned long long>(gate.ticket()));
            if (d.live.retreat(gate, getpid(), mode, device)) {
                // Same UserGuard transaction as the host timeout. The host
                // publishes the source-mode invalidation on the next compose pass.
                resize_screen(gate.good_w, gate.good_h);
                gate.restore(d.live.width, d.live.height, true);
                d.ev.notify_all();
                PN_DISPLAY_SAMPLE(1, "retreat %u %u %llu %llu", a.width, a.height,
                                  static_cast<unsigned long long>(mode.generation),
                                  static_cast<unsigned long long>(gate.ticket()));
            }
        }
        const auto accepted = gate.awaiting_copy && mode.generation == gate.confirmed ? gate.confirmed : gate.ticket();
        if (primary_binding.bind(primary, mode, accepted, device, screen_w(), screen_h())) {
            if (switching)
                PN_DISPLAY_SAMPLE(16, "rebind %u %u %u %llu", a.width, a.height, a.pitch,
                                  static_cast<unsigned long long>(primary->generation));
            if (display_probe_enabled() && dcomp::window_manager())
                PN_DISPLAY_SAMPLE(8, "sourcebind %u %u %u %llu", primary->source_id, a.width, a.height,
                                  static_cast<unsigned long long>(primary->generation));
            PN_DISPLAY_SAMPLE(8, "bound %u %u %llu %d", a.width, a.height,
                              static_cast<unsigned long long>(primary->generation), int(dcomp::window_manager()));
            PN_INFO("[display] primary %ux%u generation %llu", a.width, a.height,
                    static_cast<unsigned long long>(primary->generation));
            return st::SUCCESS;
        }
    }
    if (switching) {
        auto& live = display().live;
        if (live.phase == LiveTrial::Target && live.manager == getpid()) {
            ++live.refused;
            PN_DISPLAY_SAMPLE(12, "bindmiss %u %u %u %llu %llu", primary ? unsigned(primary->what.width) : 0u,
                              primary ? unsigned(primary->what.height) : 0u, primary ? unsigned(primary->what.format) : 0u,
                              static_cast<unsigned long long>(primary ? primary->generation : 0),
                              static_cast<unsigned long long>(gate.ticket()));
        }
    }
    return switching ? st::INVALID_PARAMETER : st::SUCCESS;
}
NTSYS(NtGdiDdDDICheckVidPnExclusiveOwnership) {
    const auto p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p)) || !valid_source(*gp<u32>(p + 4))) return st::INVALID_PARAMETER;
    if (*gp<u32>(p + 4) == 0) return st::SUCCESS;
    UserGuard guard;
    const auto& out = display().external;
    return out.owner_pid && out.owner_pid != u32(getpid()) && (out.owner_type == 2 || out.owner_type == 3)
        ? 0xC01E0000u : st::SUCCESS;
}
NTSYS(NtGdiDdDDICheckMonitorPowerState) {
    const auto p = c.arg(0);
    return p && is_adapter(*gp<u32>(p)) && valid_source(*gp<u32>(p + 4)) ? st::SUCCESS : st::INVALID_PARAMETER;
}

// The window manager gives the display the pointer's place and picture, for a cursor that the hardware draws over the
// picture. The phone shows no pointer: taken and dropped.
NTSYS(NtHWCursorUpdatePointer) { return st::SUCCESS; }

// (process that was in front, process that is now, monitor), from the window manager. win32kmin.sys counts for how long
// each app is used, and keeps the process for IsProcessForeground, which nothing here has asked for so far. A BOOL.
NTSYS(NtCompositorNotifyForegroundChanged) { return 1; }

// {hDevice, YieldPercentage}: how much of its time slice a device gives up when it waits on the GPU. One engine, which
// nobody shares: nothing.
NTSYS(NtGdiDdDDIGetYieldPercentage) {
    if (NTSTATUS s = for_device(c.arg(0)); !nt_success(s)) return s;
    gp<u32>(c.arg(0))[1] = 0;
    return st::SUCCESS;
}

// D3DKMT_GETDISPLAYMODELIST {hAdapter, source, D3DKMT_DISPLAYMODE* list@8, count@0x10}: the panel's one mode. Without
// a list the count is told; a list that is too short gets the count and BUFFER_TOO_SMALL. D3DKMT_DISPLAYMODE (44 bytes):
// {width, height, D3DDDIFORMAT, rate, rate as a fraction, scan line order, rotation, fixed output, flags, more flags} (that
// dxgi.dll counts 44 is in its code, 0x55AD8; the last four bytes say stereo, and a program then gets no mode). It makes
// DXGI_MODE_DESC of them; UIXRender looks for the first one in B8G8R8A8_UNORM (D3DDDIFMT_A8R8G8B8), else R8G8B8A8_UNORM.
NTSYS(NtGdiDdDDIGetDisplayModeList) {
    u64 p = c.arg(0);
    if (!p || !is_adapter(*gp<u32>(p))) return st::INVALID_PARAMETER;
    const u32 source = gp<u32>(p)[1];
    const auto topology = current_display_topology();
    if (source >= topology.count) return st::INVALID_PARAMETER;
    constexpr u32 kModes = 1;
    u64 list = *gp<u64>(p + 8);
    u32& count = *gp<u32>(p + 0x10);
    if (display_probe_enabled() && dcomp::window_manager()) {
        UserGuard guard;
        const auto& d = display();
        const auto kind = !list ? 2u : count < kModes ? 3u : 4u;
        static std::atomic<unsigned> samples{12}, live_samples{8};
        if (display_sample(d.gate.pending() ? live_samples : samples)) {
            const auto who = uix_boot::graphics_callers(callers_of(*c.uc));
            PN_INFO("[panel] %lld %d 1 modecaller %u %u %u %u %llu",
                    display_probe_ms(), int(getpid()), kind, who.first, who.second, who.seen,
                    static_cast<unsigned long long>(d.gate.ticket()));
            PN_INFO("[panel] %lld %d 1 modescan %u %u %d %d %llu",
                    display_probe_ms(), int(getpid()), kind, count, d.w, d.h,
                    static_cast<unsigned long long>(d.gate.ticket()));
        }
    }
    if (!list) {
        count = kModes;
        return st::SUCCESS;
    }
    if (count < kModes) {
        count = kModes;
        return st::BUFFER_TOO_SMALL;
    }
    u32* m = gp<u32>(list);
    UserGuard guard;
    const auto mode = topology.outputs[source].mode.enumeration();
    std::copy(mode.begin(), mode.end(), m);
    count = kModes;
    if (display().gate.pending() && dcomp::window_manager()) {
        PN_DISPLAY_SAMPLE(16, "modes %u %u %llu", mode[0], mode[1],
                          static_cast<unsigned long long>(display().gate.ticket()));
        PN_INFO("[display] compositor enumerated %ux%u generation %llu", mode[0], mode[1],
                static_cast<unsigned long long>(display().gate.ticket()));
    }
    PN_DISPLAY_SAMPLE(8, "enum %u %u %llu %d", mode[0], mode[1],
                      static_cast<unsigned long long>(display().gate.ticket()), int(dcomp::window_manager()));
    return st::SUCCESS;
}

}  // namespace pn::win32k
