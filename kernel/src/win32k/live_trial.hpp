#pragma once
#include "present_gate.hpp"

namespace pn::win32k {
// Session-local. All calls under UserGuard. The Android client's ordinary
// size remains stock, even while hidden, reconnecting or changing surfaces.
inline bool fold_size(unsigned w, unsigned h) {
    // Measured portrait Fold width, allowing up to 200 px of vertical insets.
    return (w == 1080 && h >= 2320 && h <= 2520) || (w == 1968 && h >= 1984 && h <= 2184);
}

struct LiveTrial {
    using Id = PresentGate::Id;
    enum Phase : unsigned { Idle, Target, Returning, Done, Failed, Restored };
    Phase phase = Idle;
    int width = 0, height = 0;
    Id until = 0, target = 0;
    int manager = 0;

    bool begin(int w, int h, Id source, const PresentGate& gate, int producer, Id now) {
        if (phase != Idle || !source || source != gate.confirmed || source != gate.ticket() ||
            gate.good_w != 1440 || gate.good_h != 2560 || producer <= 0 ||
            !fold_size(w, h)) return false;
        width = w;
        height = h;
        manager = producer;
        target = source + 1;
        until = now + 30000;
        phase = Target;
        return true;
    }

    // If the return itself fails, leave input gated. Never publish the wrong
    // buffer or start another request. The next boot has a fresh Display.
    void tick(const PresentGate& gate, int producer, Id now) {
        if (phase == Target && (now >= until || manager != producer || (gate.pending() && gate.expired(now))))
            phase = Returning;
        if (phase == Returning && gate.ticket() > target) {
            if (gate.confirmed == gate.ticket()) phase = Done;
            else if (gate.restored == gate.ticket()) phase = Restored;
            else if (gate.expired(now)) phase = Failed;
        }
    }
};
}  // namespace pn::win32k
