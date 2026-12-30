#include "../src/win32k/live_trial.hpp"
#include "../src/win32k/mode_transition.hpp"
#include "../src/win32k/present_gate.hpp"
#include "../src/win32k/mode_notice.hpp"
#include "../src/win32k/panel_metrics.hpp"
#include <cassert>
#include <cstdio>

using namespace pn::win32k;

static void trial_controls() {
    auto copy = [](bool whole) { return whole; };
    for (int scenario = 0; scenario < 5; ++scenario) {
        PresentGate gate;
        LiveTrial trial;
        assert(!trial.begin(1968,2184,1,gate,77,0));
        assert(gate.present(1,1,1440,2560,1440,2560,true,copy));
        assert(!trial.begin(1968,2184,2,gate,77,0));
        assert(!trial.begin(1229,2184,1,gate,77,0));
        assert(!trial.begin(1080,2319,1,gate,77,0));
        assert(!trial.begin(1968,2184,1,gate,0,0));
        assert(trial.begin(1968,2100,1,gate,77,0));
        gate.change(0);
        assert(!gate.accepts_input(1) && !gate.accepts_input(2));
        assert(!gate.present(2,2,1968,2100,1968,2100,false,copy));
        trial.tick(gate,77,2999);
        assert(trial.phase == LiveTrial::Target && gate.marker == 1);
        if (scenario == 0) {
            trial.tick(gate,77,3000);
            assert(trial.phase == LiveTrial::Returning && gate.pending());
            gate.change(3000);
            gate.restore(1968,2100);
            trial.tick(gate,77,3001);
            assert(trial.phase == LiveTrial::Restored && gate.marker == 1);
            assert(!gate.present(3,2,1968,2100,1440,2560,true,copy));
            assert(gate.present(3,1,1440,2560,1440,2560,true,copy));
            continue;
        }
        assert(gate.present(2,2,1968,2100,1968,2100,true,copy));
        trial.tick(gate,77,29999);
        assert(trial.phase == LiveTrial::Target && gate.marker == 2);
        if (scenario == 1) trial.until = 0;
        trial.tick(gate,scenario == 2 ? 88 : 77,scenario < 3 ? 29999 : 30000);
        assert(trial.phase == LiveTrial::Returning);
        gate.change(30000);
        if (scenario == 3) {
            trial.tick(gate,77,33000);
            assert(trial.phase == LiveTrial::Failed && !gate.accepts_input(3));
        } else {
            assert(gate.present(3,3,1440,2560,1440,2560,true,copy));
            trial.tick(gate,77,31000);
            assert(trial.phase == LiveTrial::Done && gate.marker == 3 && gate.accepts_input(3));
        }
        assert(!trial.begin(1080,2520,3,gate,77,33001));
    }
    std::puts("Live trial baseline, delayed producer, timed/manual return, changed manager and failed return passed");
}

static void handoff_controls() {
    PresentGate gate;
    LiveTrial trial;
    int attachments = 0;
    auto attach = [&] { ++attachments; };
    assert(!trial.handoff(1,1440,2560,attach));
    assert(gate.present(1,1,1440,2560,1440,2560,true,[](bool whole) { return whole; }));
    assert(trial.begin(1968,2184,1,gate,18500,0));
    gate.change(0);
    assert(!trial.handoff(1,1968,2184,attach));
    assert(!trial.handoff(2,1229,2184,attach));
    assert(trial.handoff(2,1968,2184,attach));
    assert(!trial.handoff(2,1968,2184,attach));
    assert(attachments == 1 && trial.attached == 2 && gate.pending());
    // Replay the four observed Lab20 allocations. A matching creation
    // generation cannot turn a stock-sized buffer into a valid primary.
    PrimaryMode old{2,14745600,7,1440,2560,5760,87};
    for (int i = 0; i < 4; ++i) {
        assert(trial.allocation(2,18500,old.width,old.height));
        assert(!old.fits(gate.ticket(),7,1968,2184));
    }
    assert(!trial.allocation(1,18500,1968,2184));
    assert(!trial.allocation(2,18501,1968,2184));
    assert(!trial.allocation(2,18500,1440,1920));
    assert(trial.stock == 4 && !trial.wanted && gate.marker == 1);
    for (int i = 0; i < 17; ++i) assert(trial.allocation(2,18500,1968,2184));
    assert(trial.wanted == 17 && gate.pending() && gate.marker == 1);
    trial.tick(gate,18500,3002);
    gate.change(3002);
    assert(!trial.handoff(3,1968,2184,attach));
    assert(trial.handoff(3,1440,2560,attach));
    assert(!trial.handoff(3,1440,2560,attach));
    assert(!trial.allocation(2,18500,1968,2184));
    gate.restore(1968,2184);
    assert(gate.present(3,3,1440,2560,1440,2560,true,[](bool whole) { return whole; }));
    trial.tick(gate,18500,3043);
    assert(trial.phase == LiveTrial::Done && trial.attached == 3 && attachments == 2);
    assert(gate.marker == 2 && gate.good_w == 1440 && gate.good_h == 2560);
    std::puts("Lab20 allocation replay and two single-use monitor attachments passed");
}

int main() {
    handoff_controls();
    trial_controls();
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
