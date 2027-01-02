#include "../src/win32k/present_gate.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using pn::win32k::PresentGate;
    PresentGate gate;
    int w = 1080, h = 2520, pixel = 0, calls = 0;
    auto submit = [&](PresentGate::Id submitted, PresentGate::Id allocation, int x, int y, int value, bool full = true) {
        return gate.present(submitted, allocation, x, y, w, h, full, [&](bool whole) {
            ++calls;
            if (value < 0) return false;
            assert(whole == full);
            pixel = value;
            return true;
        });
    };
    auto cover = gate.ticket();
    assert(submit(cover, cover, w, h, 11));
    assert(gate.marker == 1 && pixel == 11);
    gate.change(100);
    auto inner = gate.ticket();
    w = 1968;
    h = 2184;
    // Withhold the producer. Even a matching descriptor and repeated host wakes cannot commit.
    for (int frames = 1; frames <= 120; ++frames)
        assert(gate.pending() && gate.confirmed != inner && gate.marker == 1 && pixel == 11);
    assert(!gate.accepts_input(inner) && !gate.accepts_input(cover));
    assert(!submit(inner, cover, w, h, 12));
    assert(!submit(inner, inner, 1080, 2520, 13));
    assert(!submit(inner, inner, w, h, 14, false));
    assert(calls == 1);
    assert(!submit(inner, inner, w, h, -1) && gate.pending());
    assert(submit(inner, inner, w, h, 22));
    assert(!gate.pending() && gate.marker == 2 && pixel == 22);
    assert(gate.accepts_input(inner) && !gate.accepts_input(cover));
    assert(submit(inner, inner, w, h, 23, false) && gate.marker == 2);
    gate.change(200);
    auto back = gate.ticket();
    w = 1080;
    h = 2520;
    assert(!submit(back, cover, w, h, 11)); // stale primary despite matching dimensions
    assert(submit(back, back, w, h, 33) && gate.marker == 3 && pixel == 33);
    assert(gate.accepts_input(back) && !gate.accepts_input(cover) && !gate.accepts_input(inner));
    gate.change(300);
    auto late = gate.ticket();
    assert(!gate.expired(3299) && gate.expired(3300));
    gate.change(3300);
    gate.restore(1968, 2184);
    assert(!gate.pending() && gate.marker == 3 && pixel == 33);
    assert(!gate.request(1968, 2184) && gate.request(w, h) && gate.request(1968, 2184));
    assert(!gate.accepts_input(back) && gate.accepts_input(gate.ticket()));
    assert(!submit(late, late, w, h, 44));
    assert(!submit(back, back, w, h, 45));
    assert(submit(gate.ticket(), back, w, h, 46, false) && gate.marker == 3);
    std::puts("Delayed, partial, failed and stale presents rejected. Markers 11/22/33. Rollback passed.");
}
