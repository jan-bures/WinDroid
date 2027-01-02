// What the kernel does for MinUser.dll, the window manager of Windows 10 Mobile and of other small editions.
// It keeps windows, classes and message queues in the program itself, sends messages between programs through
// CoreMessaging, and needs from win32k only input, displays and DirectComposition. user32.dll forwards to it.
#include <cstring>

#include "../boot.hpp"
#include "../display_probe.hpp"
#include "display_topology.hpp"
#include "internal.hpp"
#include "../log.hpp"
#include "../syscall.hpp"
#include "../vm.hpp"
#include "win32k.hpp"
#include "window.hpp"

namespace pn::win32k {

// NtModerncoreProcessConnect(USERCONNECT*, BOOL* whether this is csrss.exe): what csrss gave the process
// before, again.
NTSYS(NtModerncoreProcessConnect) {
    NTSTATUS s = user_connect(c.arg(0), kMinConnect);
    if (nt_success(s)) *gp<u32>(c.arg(0)) = 0;
    *gp<u32>(c.arg(1)) = 0;
    return s;
}

// NtUserCallTwoParam(a, b, routine): small services behind one number.
NTSYS(NtUserCallTwoParam) {
    switch (c.arg32(2)) {
        case 3: { // GetMonitorInfo: a monitor and the 32-WCHAR GDI device-name result
            UserGuard guard;
            const int source = monitor_source(c.arg(0));
            const auto name = monitor_gdi_name(source);
            const bool ok = name.has_value() && c.arg(1) && AddressSpace::get().writable(c.arg(1), sizeof(*name));
            if (display().external.facilities.ready()) {
                const unsigned expected = source < 0 ? 2u : unsigned(source);
                PN_DISPLAY_SAMPLE(24, "extidentity %u %u %u %u", 6u, expected, ok ? expected : 2u, unsigned(ok));
                if (display_probe_enabled()) {
                    if (expected == 1) PN_DISPLAY_SAMPLE(16, "extviewmetric %u %u %u %u", 2u, display_view_thread_slot(), expected, unsigned(ok));
                    else PN_DISPLAY_SAMPLE(16, "extviewmetric %u %u %u %u", 2u, display_view_thread_slot(), expected, unsigned(ok));
                }
            }
            if (!ok) return 0;
            std::memcpy(gp<void>(c.arg(1)), name->data(), sizeof(*name));
            return 1;
        }
        case 4:  // RegisterLogonProcess: a process id, and the LUID in the name of its RPC endpoint, which win32k would call
            PN_INFO("[win32k] process %u looks after the logon", c.arg32(0));
            return 1;
        case 5:  // GetThreadDpiAwarenessContext
            return process_dpi_context();
    }
    PN_INFO("[win32k] NtUserCallTwoParam routine %u(%llx, %llx) not supported", c.arg32(2), (unsigned long long)c.arg(0), (unsigned long long)c.arg(1));
    return 0;
}

}  // namespace pn::win32k
