#include "../src/win32k/mode_transition.hpp"
#include "../src/win32k/present_gate.hpp"
#include "../src/win32k/mode_notice.hpp"
#include "../src/win32k/panel_metrics.hpp"
#include <cassert>
#include <cstdio>

using namespace pn::win32k;

int main() {
    PresentGate gate;
    PrimaryBinding<int> binding;
    auto first = std::make_shared<int>(11), inner = std::make_shared<int>(22);
    auto invalid = std::make_shared<int>(33);
    auto copy = [](bool full) { return full; };
    assert(gate.present(1, 1, 1080, 2520, 1080, 2520, true, copy));
    ModeNotice notice;
    notice.establish(15254, false, 1);
    notice.establish(19041, true, 1);
    assert(!notice.take(2, true, false));
    notice.establish(15254, true, 1);
    assert(!notice.take(1, true, false)); // startup
    int pulses = 0;
    auto publish = [&](std::uint64_t name, const void* data, unsigned size) {
        assert(name == 0x41c61629a3bc5835ULL && data == nullptr && !size);
        ++pulses;
        return true;
    };
    gate.change(100);
    assert(!notice.take(2, false, false) && !notice.take(2, true, true));
    assert(ModeNotice::send(notice.take(2, true, false), gate.ticket(), publish));
    assert(!ModeNotice::send(notice.take(2, true, false), gate.ticket(), publish));
    assert(pulses == 1 && gate.pending() && gate.marker == 1);
    assert(!gate.accepts_input(2)); // even a delivered wakeup does not produce a frame
    static_assert(kPresentModeChanged == 0xC01E0005);
    auto check = [&](bool manager, int generation, int* object, unsigned now = 101) {
        return binding.check(manager, gate.expired(now), gate.confirmed, gate.ticket(),
                             generation, binding.serial.load(), object);
    };
    assert(check(true, 1, first.get()) == Transition::Requery);
    assert(check(false, 1, first.get()) == Transition::Reject);
    assert(check(true, 2, inner.get()) == Transition::Reject);
    auto request = LayoutChange::for_screen(gate.ticket(), 1968, 2184);
    int notified = 0;
    auto callback = [&](unsigned msg, unsigned wp, unsigned lp) {
        assert(msg == 0x7e && wp == 32 && (lp & 65535) == 1968 && (lp >> 16) == 2184);
        ++notified;
    };
    assert(request.deliver(gate.ticket(), callback) && notified == 1);
    assert(!binding.matches(0, inner.get()) && gate.pending());
    PrimaryMode good{2, 1968ull * 2184 * 4, 9, 1968, 2184, 7872, 87};
    auto bind = [&](PrimaryMode mode) { return binding.bind(inner, mode, gate.ticket(), 9, 1968, 2184); };
    auto bad = good;
    --bad.bytes;
    assert(!bind(bad));
    bad = good; bad.pitch = 7871;
    assert(!bind(bad));
    bad = good; bad.device = 8;
    assert(!bind(bad));
    bad = good; bad.generation = 1;
    assert(!bind(bad));
    bad = good; bad.format = 0;
    assert(!bind(bad));
    bad = good; bad.width = 492; bad.height = 546; // effective pixels cannot bind as scanout
    assert(!bind(bad));
    assert(bind(good));
    const auto queued = binding.serial.load();
    assert(!binding.matches(queued, first.get()));
    assert(binding.bind(invalid, good, gate.ticket(), 9, 1968, 2184));
    assert(!binding.matches(queued, inner.get()));
    invalid.reset();
    assert(binding.selected.expired());
    assert(bind(good) && !binding.matches(queued, inner.get()));
    assert(gate.pending() && gate.marker == 1); // setter and callback alone cannot commit
    assert(check(true, 2, inner.get(), 3100) == Transition::Reject);
    assert(check(false, 2, inner.get()) == Transition::Reject);
    assert(check(true, 2, first.get()) == Transition::Reject);
    assert(check(true, 2, inner.get(), 3099) == Transition::Copy);
    assert(gate.present(2, 2, 1968, 2184, 1968, 2184, true, copy));
    assert(gate.marker == 2 && !gate.pending());
    gate.change(300);
    assert(check(true, 1, first.get(), 301) == Transition::Reject);
    assert(!request.deliver(gate.ticket(), callback) && notified == 1);
    assert(!bind(good));
    const auto stale = notice.take(gate.ticket(), true, false);
    assert(stale == 3 && gate.expired(3300));
    gate.change(3300);
    gate.restore(1080, 2520);
    assert(!ModeNotice::send(stale, gate.ticket(), publish));
    assert(ModeNotice::send(notice.take(gate.ticket(), true, false), gate.ticket(), publish));
    assert(pulses == 2 && gate.confirmed == 2 && gate.marker == 2);
    assert(!ModeNotice::send(notice.take(3, true, false), gate.ticket(), publish));
    std::puts("Empty mode notifications, stale suppression and rollback passed");
    std::puts("Live primary selection and stale callback controls passed");
}
