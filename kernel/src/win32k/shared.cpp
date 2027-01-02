// Data that win32k shares with user32: SHAREDINFO and what it points at.
#include <cstring>

#include "../boot.hpp"
#include "../display_probe.hpp"
#include "../log.hpp"
#include "../nls.hpp"
#include "../syscall.hpp"
#include "../wow/wow.hpp"
#include "display_topology.hpp"
#include "draw.hpp"
#include "gdi.hpp"
#include "window.hpp"

namespace pn::win32k {

namespace {

// The byte tables between the ANSI and OEM code pages; single bytes of a double-byte code
// page that are lead bytes map to themselves.
void fill_code_page_tables(u64 psi) {
    for (int b = 0; b < 256; ++b) {
        std::string one(1, static_cast<char>(b));
        auto convert = [&](u32 from, u32 to) -> u8 {
            if (from == to) return static_cast<u8>(b);
            std::u16string w = cp_to_utf16(from, one);
            if (w.size() != 1) return static_cast<u8>(b);
            std::string out = cp_from_utf16(to, w);
            return out.size() == 1 ? static_cast<u8>(out[0]) : '?';
        };
        gp<u8>(psi + srv::cAnsiToOem)[b] = convert(g_config.acp, g_config.oemcp);
        gp<u8>(psi + srv::cOemToAnsi)[b] = convert(g_config.oemcp, g_config.acp);
    }
}

constexpr u32 kMaxHandles = 0x8000;
constexpr u64 kDispInfoSize = 0x1000;

struct Shared {
    u64 server_info = 0;
    u64 handles = 0;
    u64 disp_info = 0;
    u64 desk = 0;  // DESKTOPINFO
    u64 desk_plain = 0;  // the same without composition, see show_composition
    u32 next_handle = 1;  // index 0 is never used: a null handle
    svector<u32> free_handles;
    u64 monitor = 0;  // primary monitor handle
    u64 external_monitor = 0, external_record = 0;
    Shared() {
        server_info = shm_alloc(srv::Size);
        disp_info = shm_alloc(kDispInfoSize);
        handles = shm_alloc(u64(kMaxHandles) * he::Size);
        desk = shm_alloc(di::Size);
        *gp<u64>(desk + di::pvDesktopBase) = kSessionBase;
        *gp<u32>(desk + di::flags) = 1;
        desk_plain = shm_alloc(di::Size);
        std::memcpy(gp<void>(desk_plain), gp<void>(desk), di::Size);
        *gp<u32>(desk_plain + di::flags) = 0;
        *gp<u64>(server_info + srv::cHandleEntries) = 1;
        // No thread's copies are ever filled, so these make user32 ask every time.
        for (u64 at : {srv::dwKeyCache, srv::dwAsyncKeyCache, srv::cCaptures}) *gp<u32>(server_info + at) = 1;
        fill_code_page_tables(server_info);
        fill_server_metrics(server_info);
    }
};

Shared& shared() { return shared_state<Shared>(SLOT_SHARED); }

}  // namespace

u64 server_info() { return shared().server_info; }
u64 desktop_info(bool composited) { return composited ? shared().desk : shared().desk_plain; }
u64 heap_base() { return kSessionBase; }

// The desktop heap is the session's memory as a whole: user32 can read all of it in place.
u64 heap_alloc(u64 size) { return shm_alloc(size); }
void heap_free(u64 p) { shm_free(p); }

u64 handle_alloc(u8 type, u64 obj, u32 owner_tid) {
    UserGuard g;
    Shared& s = shared();
    u32 i;
    if (!s.free_handles.empty()) {
        i = s.free_handles.back();
        s.free_handles.pop_back();
    } else {
        if (s.next_handle >= kMaxHandles) fatal("win32k: out of user handles");
        i = s.next_handle++;
        *gp<u64>(s.server_info + srv::cHandleEntries) = s.next_handle;
    }
    u64 e = s.handles + u64(i) * he::Size;
    u16 uniq = static_cast<u16>((*gp<u16>(e + he::wUniq) + 1) & 0x7FFF);
    if (!uniq) uniq = 1;
    *gp<u64>(e + he::phead) = obj;
    *gp<u64>(e + he::pOwner) = owner_tid;
    *gp<u64>(e + he::pDesk) = kSessionBase;
    *gp<u8>(e + he::bType) = type;
    *gp<u8>(e + he::bFlags) = 0;
    *gp<u16>(e + he::wUniq) = uniq;
    u64 h = i | (u64(uniq) << 16);
    if (obj) *gp<u64>(obj) = h;
    return h;
}

static u64 entry_of(Shared& s, u64 h) {
    u32 i = h & 0xFFFF;
    if (!i || i >= s.next_handle) return 0;
    u64 e = s.handles + u64(i) * he::Size;
    u16 uniq = (h >> 16) & 0x7FFF;
    if (uniq && uniq != 0x7FFF && uniq != *gp<u16>(e + he::wUniq)) return 0;
    return e;
}

u64 handle_object(u64 h, u8 type) {
    UserGuard g;
    u64 e = entry_of(shared(), h);
    if (!e || *gp<u8>(e + he::bType) != type || (*gp<u8>(e + he::bFlags) & 1)) return 0;
    return *gp<u64>(e + he::phead);
}

void handle_free(u64 h) {
    UserGuard g;
    Shared& s = shared();
    u64 e = entry_of(s, h);
    if (!e || *gp<u8>(e + he::bType) == TYPE_FREE) return;
    *gp<u8>(e + he::bType) = TYPE_FREE;
    *gp<u64>(e + he::phead) = 0;
    *gp<u64>(e + he::pOwner) = 0;
    s.free_handles.push_back(h & 0xFFFF);
}

std::vector<u64> handle_objects(u8 type) {
    UserGuard g;
    Shared& s = shared();
    std::vector<u64> out;
    for (u32 i = 1; i < s.next_handle; ++i) {
        u64 e = s.handles + u64(i) * he::Size;
        if (*gp<u8>(e + he::bType) == type) out.push_back(*gp<u64>(e + he::phead));
    }
    return out;
}

// DISPLAYINFO {u32 count; u64 primary@8, first@0x10; three RECTs@0x18}.
// Original 15254 GetMonitorInfoW uses monitor bounds@0x1c/0x2c/0x3c
// and work@0x4c/0x5c/0x6c. Monitor selection also reads the DISPLAYINFO
// virtual rectangles at 0x18/0x28/0x38. Retain the single-output ABI;
// populate all slots only for the prepared dock path.
static void mirror_rectangles(u64 record, const std::array<std::uint32_t, 3>& offsets, Rect rect) {
    for (auto offset : offsets) *gp<Rect>(record + offset) = rect;
}
u64 the_monitor() {
    UserGuard g;
    Shared& s = shared();
    if (!s.monitor) {
        u64 m = shm_alloc(0x200);
        s.monitor = handle_alloc(TYPE_MONITOR, m, 0);
        *gp<u32>(m + 0x18) = shared_monitor_flags(0, true);
        for (u64 at : {m + 0x1c, m + 0x2c, s.disp_info + 0x18})
            *gp<Rect>(at) = Rect{0, 0, screen_w(), screen_h()};
        *gp<u16>(m + 0x3c) = *gp<u16>(m + 0x3e) = 96;
        *gp<u32>(s.disp_info) = 1;
        *gp<u64>(s.disp_info + 8) = *gp<u64>(s.disp_info + 0x10) = m;
    }
    auto& facilities = display().external.facilities;
    if (facilities.prepared() && !s.external_monitor) {
        // Prepare the distinct shared monitor adjacent to the primary, before
        // any WOW client maps the shared user area. Publish only when ready.
        s.external_record = shm_alloc(0x200);
        s.external_monitor = handle_alloc(TYPE_MONITOR, s.external_record, 0);
        // Migrate the primary work rectangle before publishing a second
        // monitor. The raw monitor bounds must remain a full rectangle.
        const u64 primary = *gp<u64>(s.disp_info + 8);
        const Rect legacy_work = *gp<Rect>(primary + shared_work_rect_offset(false));
        const Rect primary_bounds = *gp<Rect>(primary + 0x1c);
        mirror_rectangles(primary, kSharedMonitorBounds, primary_bounds);
        mirror_rectangles(primary, kSharedMonitorWork, legacy_work);
        mirror_rectangles(s.disp_info, kSharedVirtualBounds, primary_bounds);
        facilities.mark(ExternalFacilities::Monitor);
    }
    if (facilities.prepared()) {
        const auto primary = *gp<u64>(s.disp_info + 8);
        const auto mode = facilities.mode;
        const Rect ext{screen_w(), 0, screen_w() + int(mode.width), int(mode.height)};
        auto& current = *gp<Rect>(s.external_record + 0x1c);
        if (current.left != ext.left || current.top != ext.top || current.right != ext.right || current.bottom != ext.bottom) {
            mirror_rectangles(s.external_record, kSharedMonitorBounds, ext);
            mirror_rectangles(s.external_record, kSharedMonitorWork, ext);
        }
        // The selected cold-dock trial completes only when this ordinary
        // monitor record has actually been allocated and all backing exists.
        if (facilities.complete_cold() && display_probe_enabled())
            PN_INFO("[panel] %lld %d 0 extcold %u %u %u %u", display_probe_ms(), int(getpid()),
                    1u, facilities.installed, 2u, 1u);
        auto& external_flags = *gp<u32>(s.external_record + 0x18);
        external_flags = shared_monitor_flags(external_flags, facilities.ready());
        if (facilities.ready()) {
            *gp<u64>(primary + 0x10) = s.external_record;
            // The first monitor in the chain remains the primary.
            *gp<u64>(s.disp_info + 0x10) = primary;
            const bool newly_ready = *gp<u32>(s.disp_info) != 2;
            *gp<u32>(s.disp_info) = 2;
            mirror_rectangles(s.disp_info, kSharedVirtualBounds, virtual_screen());
            if (newly_ready) {
                fill_screen_metrics(s.server_info);
                sync_desktop_geometry();
                if (display_probe_enabled()) {
                    const auto& out = display().external;
                    PN_INFO("[panel] %lld %d 0 externalstate %u %u %llu %llu %u", display_probe_ms(), int(getpid()),
                            facilities.installed, out.flips.load(),
                            static_cast<unsigned long long>(out.gate.ticket()),
                            static_cast<unsigned long long>(out.gate.confirmed), 2u);
                }
            }
        } else {
            *gp<u64>(primary + 0x10) = 0;
            *gp<u64>(s.disp_info + 0x10) = primary;
            *gp<u32>(s.disp_info) = 1;
            mirror_rectangles(s.disp_info, kSharedVirtualBounds, *gp<Rect>(primary + 0x1c));
        }
    }
    return s.monitor;
}

u64 monitor_for_source(u32 source) {
    const u64 primary = the_monitor();
    if (!source) return primary;
    return source == 1 && display().external.facilities.ready() ? shared().external_monitor : 0;
}
int monitor_source(u64 handle) {
    if (handle && handle == monitor_for_source(0)) return 0;
    if (handle && handle == monitor_for_source(1)) return 1;
    return -1;
}

void screen_in_monitor() {
    the_monitor();
    Shared& s = shared();
    const u64 m = *gp<u64>(s.disp_info + 8);
    const Rect bounds{0, 0, screen_w(), screen_h()};
    *gp<Rect>(m + 0x1c) = bounds;
    if (display().external.facilities.prepared()) {
        mirror_rectangles(m, kSharedMonitorBounds, bounds);
        mirror_rectangles(s.disp_info, kSharedVirtualBounds, virtual_screen());
    } else {
        *gp<Rect>(s.disp_info + 0x18) = bounds;
    }
}

Rect& work_area(unsigned source) {
    the_monitor();
    auto& s = shared();
    const u64 record = source == 1 && display().external.facilities.ready()
        ? s.external_record : *gp<u64>(s.disp_info + 8);
    return *gp<Rect>(record + shared_work_rect_offset(display().external.facilities.prepared()));
}

void set_work_area(unsigned source, Rect rect) {
    UserGuard guard;
    work_area(source) = rect;
    if (display().external.facilities.prepared()) {
        auto& s = shared();
        const u64 record = source == 1 && display().external.facilities.ready()
            ? s.external_record : *gp<u64>(s.disp_info + 8);
        mirror_rectangles(record, kSharedMonitorWork, rect);
    }
}

// NtUserGetHDevName(hmonitor, WCHAR[32])
NTSYS(NtUserGetHDevName) {
    const int source = monitor_source(c.arg(0));
    if (display().external.facilities.ready()) {
        const unsigned expected = source < 0 ? 2u : unsigned(source);
        const bool ok = source >= 0 && c.arg(1);
        PN_DISPLAY_SAMPLE(24, "extidentity %u %u %u %u", 4u, expected, ok ? expected : 2u, unsigned(ok));
    }
    const auto name = monitor_gdi_name(source);
    if (!name || !c.arg(1)) return 0;
    // Keep this legacy entry point's existing short, NUL-terminated write size.
    constexpr auto bytes = sizeof(u"\\\\.\\DISPLAY1");
    std::memcpy(gp<void>(c.arg(1)), name->data(), bytes);
    return 1;
}

// The connection information of 15254 is 8 bytes shorter, at the end.
NTSTATUS user_connect(u64 info, u32 size) {
    gdi_connect();
    the_monitor();
    // USERCONNECT {u32 ulVersion, ulCurrentVersion; SHAREDINFO siClient}
    if (size < kMinConnect) {
        PN_INFO("[win32k] user connect: %u bytes of connection information is too little", size);
        return st::INFO_LENGTH_MISMATCH;
    }
    Shared& s = shared();
    std::memset(gp<void>(info), 0, size);
    *gp<u32>(info + 0) = 0x00050000;
    *gp<u32>(info + 4) = 0x00050000;
    u64 sh = info + 8;
    // 32-bit code cannot reach the session's memory: it has a view of this part of it, and subtracts the difference.
    const u64 delta = !wow::active() ? 0 : s.external_record
        ? wow::shared_view({{s.server_info, srv::Size}, {s.handles, u64(kMaxHandles) * he::Size},
                            {s.disp_info, kDispInfoSize}, {*gp<u64>(s.disp_info + 8), 0x200}, {s.external_record, 0x200}})
        : wow::shared_view({{s.server_info, srv::Size}, {s.handles, u64(kMaxHandles) * he::Size},
                            {s.disp_info, kDispInfoSize}, {*gp<u64>(s.disp_info + 8), 0x200}});
    *gp<u64>(sh + si::psi) = s.server_info - delta;
    *gp<u64>(sh + si::aheList) = s.handles - delta;
    *gp<u32>(sh + si::HeEntrySize) = he::Size;
    *gp<u64>(sh + si::pDispInfo) = s.disp_info - delta;
    *gp<u64>(sh + si::ulSharedDelta) = windows_mobile() ? 0 - delta : delta;  // MinUser.dll adds it, user32.dll subtracts it
    if (size >= 8 + si::Size) fill_default_message_maps(sh);  // MinUser.dll has no use for them
    PN_INFO("[win32k] process connected to the user server");
    return st::SUCCESS;
}

void bind(u64 win32u_base) { bind_syscalls(win32u_base, "win32u.dll"); }

}  // namespace pn::win32k
