#include "../src/win32k/live_trial.hpp"
#include "../src/win32k/mode_transition.hpp"
#include "../src/win32k/present_gate.hpp"
#include "../src/win32k/mode_notice.hpp"
#include "../src/win32k/panel_metrics.hpp"
#include "../../apps/calculator/viewport.hpp"
#include <cassert>
#include <cstdio>

using namespace pn::win32k;

static void layout_controls(int width, int height) {
    PresentGate gate;
    LiveTrial trial;
    constexpr auto core = u"Windows.UI.Core.CoreWindow";
    auto copy = [](bool whole) { return whole; };
    assert(gate.present(1,1,1440,2560,1440,2560,true,copy));
    assert(!trial.follows(1,core,1440,2560));
    assert(trial.begin(width,height,1,gate,23818,100));
    gate.change(100);
    assert(!trial.follows(1,core,1440,2560));
    assert(!trial.follows(2,u"Dialog",1440,2560));
    assert(!trial.follows(2,core,1440,2500));
    assert(trial.follows(2,core,1440,2560));
    // Lab22 reselected the original primary 18ms after the request.
    assert(trial.retain(gate,23818,2,1,1440,2560,118));
    assert(!trial.retain(gate,23818,1,1,1440,2560,118));
    assert(!trial.retain(gate,23819,2,1,1440,2560,118));
    assert(!trial.retain(gate,23818,2,2,1440,2560,118));
    assert(!trial.retain(gate,23818,2,1,width,height,118));
    assert(!trial.retain(gate,23818,2,1,1440,2560,850));
    assert(!gate.present(2,1,1440,2560,width,height,true,copy));
    assert(!gate.present(2,2,width,height,width,height,false,copy));
    assert(gate.blocked() && gate.marker == 1 && !gate.accepts_input(2));
    assert(gate.present(2,2,width,height,width,height,true,copy));
    assert(!trial.retain(gate,23818,2,1,1440,2560,150));
    assert(gate.marker == 2 && gate.accepts_input(2));
    trial.until = 0;
    trial.tick(gate,23818,200);
    gate.change(200);
    assert(!trial.follows(2,core,1440,2560));
    assert(trial.follows(3,core,width,height));
    assert(!trial.follows(3,core,1440,2560));
    assert(gate.present(3,3,1440,2560,1440,2560,true,copy));
    assert(gate.marker == 3 && gate.accepts_input(3));
}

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
            gate.restore(1968,2100,true);
            trial.tick(gate,77,3001);
            assert(trial.phase == LiveTrial::Returning && gate.marker == 1);
            assert(!gate.present(3,2,1968,2100,1440,2560,true,copy));
            assert(gate.present(3,1,1440,2560,1440,2560,true,copy));
            trial.tick(gate,77,3002);
            assert(trial.phase == LiveTrial::Restored && gate.marker == 1);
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

static void retreat_controls() {
    for (int scenario = 0; scenario < 3; ++scenario) {
        PresentGate gate;
        LiveTrial trial;
        struct Buffer { unsigned generation = 1, device = 7; };
        PrimaryBinding<Buffer> binding;
        auto stock = std::make_shared<Buffer>();
        auto whole = [](bool full) { return full; };
        PrimaryMode mode{1,14745600,7,1440,2560,5760,87};
        assert(binding.bind(stock,mode,1,7,1440,2560));
        assert(gate.present(1,1,1440,2560,1440,2560,true,whole));
        assert(trial.begin(1968,2184,1,gate,28927,0));
        gate.change(0);
        assert(!binding.bind(stock,mode,2,7,1968,2184));
        assert(!trial.retreat(gate,28928,mode,7));
        assert(!trial.retreat(gate,28927,mode,8));
        auto invalid = mode;
        invalid.bytes--;
        assert(!trial.retreat(gate,28927,invalid,7));
        invalid = mode;
        invalid.generation = 2;
        assert(!trial.retreat(gate,28927,invalid,7));
        assert(trial.retreat(gate,28927,mode,7));
        assert(!trial.retreat(gate,28927,mode,7));
        gate.change(28);
        gate.restore(1968,2184,true);
        assert(binding.bind(stock,mode,gate.confirmed,7,1440,2560));
        assert(!binding.matches(1,stock.get()) && binding.matches(2,stock.get()));
        assert(binding.stock_source(2,mode,1,3,1440,2560));
        assert(!binding.stock_source(1,mode,1,3,1440,2560));
        assert(!binding.stock_source(2,invalid,1,3,1440,2560));
        invalid = mode;
        invalid.device++;
        assert(!binding.stock_source(2,invalid,1,3,1440,2560));
        assert(!gate.present(2,1,1440,2560,1440,2560,true,whole));
        assert(!gate.present(3,1,1440,2560,1440,2560,false,[](bool) { return true; }));
        assert(!gate.present(3,1,1440,2560,1440,2560,true,[](bool) { return false; }));
        trial.tick(gate,28927,285);
        assert(trial.phase == LiveTrial::Returning && !gate.accepts_input(3));
        if (!scenario) {
            trial.tick(gate,28927,3028);
            assert(trial.phase == LiveTrial::Failed && gate.blocked());
            continue;
        }
        if (scenario == 2) {
            mode.generation = 3;
            stock = std::make_shared<Buffer>();
            stock->generation = 3;
            assert(binding.bind(stock,mode,3,7,1440,2560));
        }
        assert(gate.present(3,mode.generation,1440,2560,1440,2560,true,whole));
        trial.tick(gate,28927,300);
        assert(trial.phase == (scenario == 1 ? LiveTrial::Restored : LiveTrial::Done));
        assert(gate.accepts_input(3) && gate.marker == static_cast<unsigned>(scenario));
    }
    std::puts("Lab21 replay: stalled return failed, retained and new full stock presents distinguished");
}

static void stock_controls() {
    PresentGate gate;
    LiveTrial trial;
    assert(gate.present(1,1,1440,2560,1440,2560,true,[](bool whole) { return whole; }));
    assert(trial.begin(1968,2184,1,gate,18500,0));
    gate.change(0);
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
    assert(!trial.allocation(2,18500,1968,2184));
    gate.restore(1968,2184,true);
    assert(gate.present(3,3,1440,2560,1440,2560,true,[](bool whole) { return whole; }));
    trial.tick(gate,18500,3043);
    assert(trial.phase == LiveTrial::Done);
    assert(gate.marker == 2 && gate.good_w == 1440 && gate.good_h == 2560);
    std::puts("Lab20 allocation replay and fresh stock return passed");
}

static void native_controls(int w, int h, int target_w, int target_h) {
    auto copy = [](bool full) { return full; };
    for (bool committed : {false,true}) {
        PresentGate gate;
        LiveTrial trial;
        assert(gate.present(1,1,w,h,w,h,true,copy));
        assert(!trial.begin(target_w,target_h,1,gate,77,0));
        assert(!trial.begin(w,h,1,gate,77,0,true));
        assert(!trial.begin(target_w,target_h-1,1,gate,77,0,true));
        assert(!trial.begin(target_w,target_h,2,gate,77,0,true));
        assert(!trial.begin(target_w,target_h,1,gate,0,0,true));
        assert(trial.begin(target_w,target_h,1,gate,77,0,true));
        assert(trial.source_width == w && trial.source_height == h);
        gate.change(0);
        assert(trial.follows(2,u"Windows.UI.Core.CoreWindow",w,h));
        assert(!trial.follows(2,u"Windows.UI.Core.CoreWindow",1440,2560));
        assert(!trial.follows(2,u"Dialog",w,h));
        assert(trial.allocation(2,77,w,h) && trial.stock == 1);
        assert(trial.allocation(2,77,target_w,target_h) && trial.wanted == 1);
        assert(!trial.allocation(2,77,1440,2560));
        assert(!trial.retain(gate,77,2,1,w,h,18));
        assert(!trial.retain(gate,77,2,1,w,h,100));
        struct OldFront { unsigned generation = 1, device = 7; };
        PrimaryBinding<OldFront> binding;
        auto old = std::make_shared<OldFront>();
        const PrimaryMode source{1,std::uint64_t(w)*h*4,7,unsigned(w),unsigned(h),unsigned(w*4),87};
        assert(binding.bind(old,source,1,7,w,h));
        assert(binding.check(true,false,gate.confirmed,gate.ticket(),1,1,old.get()) == Transition::Requery);
        assert(!gate.present(2,2,target_w,target_h,target_w,target_h,false,copy));
        if (committed) {
            assert(gate.present(2,2,target_w,target_h,target_w,target_h,true,copy));
            assert(gate.accepts_input(2));
            trial.tick(gate,77,30000);
        } else {
            auto mode = PrimaryMode{1,std::uint64_t(w)*h*4,7,unsigned(w),unsigned(h),unsigned(w*4),87};
            assert(!trial.retreat(gate,78,mode,7));
            assert(trial.retreat(gate,77,mode,7));
        }
        assert(trial.phase == LiveTrial::Returning);
        gate.change(30000);
        if (!committed) gate.restore(target_w,target_h,true);
        assert(trial.follows(3,u"Windows.UI.Core.CoreWindow",target_w,target_h));
        assert(!trial.follows(3,u"Windows.UI.Core.CoreWindow",w,h));
        assert(!gate.present(3,3,1440,2560,w,h,true,copy));
        assert(!gate.present(3,committed ? 3 : 1,w,h,w,h,false,copy));
        assert(gate.present(3,committed ? 3 : 1,w,h,w,h,true,copy));
        trial.tick(gate,77,30001);
        assert(trial.phase == (committed ? LiveTrial::Done : LiveTrial::Restored));
        assert(gate.good_w == w && gate.good_h == h && gate.accepts_input(3));
        assert(!trial.begin(target_w,target_h,3,gate,77,30002,true));
    }
}

int main() {
    native_controls(1968,2184,1080,2520);
    native_controls(1080,2520,1968,2184);
    stock_controls();
    retreat_controls();
    for (unsigned w : {1080u, 1968u}) {
        const unsigned h = w == 1080 ? 2384 : 2184;
        ViewportTrial app;
        assert(app.sample(1440,2560,4) == ViewportTrial::Ignore);
        assert(!app.beside(492,510) && app.beside(640,360));
        app.samples = 901;
        assert(app.sample(w,h,4) == ViewportTrial::Ignore);
        assert(app.sample(1440,2560,4) == ViewportTrial::Observe);
        assert(app.sample(w,h,0) == ViewportTrial::Ignore);
        assert(app.sample(1229,2184,4) == ViewportTrial::Ignore);
        assert(app.sample(w,h,4) == ViewportTrial::Resize);
        assert(app.sample(w,h,4) == ViewportTrial::Ignore);
        assert(!app.beside(360,590)); // request alone cannot switch layout
        assert(app.beside(w/4.,h/4.) == (w == 1968));
        assert(app.sample(1440,2560,4) == ViewportTrial::Resize);
        assert(app.sample(w,h,4) == ViewportTrial::Ignore);
        assert(!app.beside(360,590));
    }
    layout_controls(1968,2184);
    layout_controls(1080,2384);
    trial_controls();
    PresentGate gate;
    PrimaryBinding<int> binding;
    auto first = std::make_shared<int>(11), inner = std::make_shared<int>(22);
    auto invalid = std::make_shared<int>(33);
    auto copy = [](bool full) { return full; };
    assert(gate.present(1, 1, 1080, 2520, 1080, 2520, true, copy));
    ModeNotice notice;
    static_assert(ModeNotice::dock_ticket(true, true, false, 15254, 1) == 1);
    static_assert(!ModeNotice::dock_ticket(false, true, false, 15254, 1));
    static_assert(!ModeNotice::dock_ticket(true, false, false, 15254, 1));
    static_assert(!ModeNotice::dock_ticket(true, true, true, 15254, 1));
    static_assert(!ModeNotice::dock_ticket(true, true, false, 19041, 1));
    static_assert(!ModeNotice::dock_ticket(true, true, false, 15254, 0));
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
