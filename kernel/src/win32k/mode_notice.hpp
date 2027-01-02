#pragma once
#include <cstdint>

namespace pn::win32k {

// Build 15254 win32kbase posts this session-scoped, empty WNF state after
// the optional DWM call. DisplayManager subscribes and rechecks the display.
// This is not a monitor arrival and carries no geometry or frame completion.
struct ModeNotice {
    using Id = std::uint64_t;
    static constexpr Id name = 0x41c61629a3bc5835ULL;
    Id last = 0;

    // Under UserGuard. The guest knows its build, the separate host may not.
    void establish(unsigned build, bool manager, Id generation) {
        if (!last && build == 15254 && manager) last = generation;
    }

    Id take(Id generation, bool ready, bool closing) {
        if (!last || generation <= last || !ready || closing) return 0;
        last = generation;
        return last;
    }

    // An actual attached, fully backed second output changes the display
    // configuration without changing the existing primary generation.
    // The attach caller supplies its one-time success, never a repeated probe.
    static constexpr Id dock_ticket(bool newly_attached, bool ready, bool closing, unsigned build, Id generation) {
        return newly_attached && ready && !closing && build == 15254 ? generation : 0;
    }

    // Notifications are invalidations. Re-read the current mode on receipt.
    template<class Publish>
    static bool send(Id selected, Id current, Publish publish) {
        if (!selected || selected != current) return false;
        return publish(name, nullptr, 0);
    }
};
}  // namespace pn::win32k
