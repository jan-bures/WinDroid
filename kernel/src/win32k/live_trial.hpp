#pragma once
#include <string_view>
#include "present_gate.hpp"
#include "mode_transition.hpp"

namespace pn::win32k {
// Session-local. All calls under UserGuard. The Android client's ordinary
// size remains its launch size, even while hidden or reconnecting.
inline bool fold_size(unsigned w, unsigned h) {
    // Measured portrait Fold width, allowing up to 200 px of vertical insets.
    return (w == 1080 && h >= 2320 && h <= 2520) || (w == 1968 && h >= 1984 && h <= 2184);
}

inline bool native_panel(int w, int h) {
    return (w == 1968 && h == 2184) || (w == 1080 && h == 2520);
}

struct LiveTrial {
    using Id = PresentGate::Id;
    enum Phase : unsigned { Idle, Target, Returning, Done, Failed, Restored };
    Phase phase = Idle;
    int width = 0, height = 0, source_width = 0, source_height = 0;
    Id until = 0, target = 0;
    int manager = 0;
    unsigned wanted = 0, stock = 0, refused = 0;
    // Keep the historical stock-source grace period. A native-source trial
    // instead returns the existing mode-changed status on the first old
    // present: Lab43 made only one retained flip and never queried or allocated
    // the target. Neither path publishes source pixels as a target frame.
    bool retain(const PresentGate& gate, int pid, Id submitted, Id generation,
                int w, int h, Id now) const {
        return !native_panel(source_width, source_height) &&
               phase == Target && manager == pid && target == gate.ticket() &&
               submitted == target && gate.pending() && gate.reported != target &&
               generation == gate.confirmed && gate.good_w == w && gate.good_h == h &&
               now < until && now - gate.started < 750;
    }

    // Only follow full-panel CoreWindows. Never resize dialogs, views,
    // partially covered work areas or windows that chose another size.
    bool follows(Id ticket, std::u16string_view name, int w, int h) const {
        if (!target || name != u"Windows.UI.Core.CoreWindow") return false;
        if (ticket == target && phase == Target) return w == source_width && h == source_height;
        return ticket == target + 1 && phase != Target && w == width && h == height;
    }

    // Only the source primary from the last confirmed generation can cancel
    // an uncommitted switch. Never bind it to the requested geometry.
    bool retreat(const PresentGate& gate, int pid, const PrimaryMode& mode, unsigned device) {
        if (phase != Target || manager != pid || target != gate.ticket() || !gate.pending() ||
            gate.good_w != source_width || gate.good_h != source_height ||
            !mode.fits(gate.confirmed, device, gate.good_w, gate.good_h)) return false;
        phase = Returning;
        return true;
    }

    // Count dimension matches independently of the bounded startup logs.
    // A matching allocation need not be a scanout or even a back buffer.
    bool allocation(Id generation, int pid, int w, int h) {
        if (phase != Target || generation != target || pid != manager) return false;
        if (w == width && h == height) ++wanted;
        else if (w == source_width && h == source_height) ++stock;
        else return false;
        return true;
    }

    bool begin(int w, int h, Id source, const PresentGate& gate, int producer, Id now,
               bool native = false) {
        const bool pair = native
            ? native_panel(gate.good_w, gate.good_h) && native_panel(w, h) &&
              (w != gate.good_w || h != gate.good_h)
            : gate.good_w == 1440 && gate.good_h == 2560 && fold_size(w, h);
        if (phase != Idle || !source || source != gate.confirmed || source != gate.ticket() ||
            gate.blocked() || producer <= 0 || !pair) return false;
        source_width = gate.good_w;
        source_height = gate.good_h;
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
            else if (gate.restored == gate.ticket() && !gate.awaiting_copy) phase = Restored;
            else if (gate.expired(now)) phase = Failed;
        }
    }
};
}  // namespace pn::win32k
