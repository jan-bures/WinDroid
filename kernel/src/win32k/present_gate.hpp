#pragma once
#include <atomic>
#include <cstdint>

namespace pn::win32k {

// Session shared. Only ticket() is used outside UserGuard, at allocation and submission.
// A request, including A -> B -> A, always retires the previous ticket.
struct PresentGate {
    using Id = std::uint64_t;
    std::atomic<Id> generation{1};
    Id reported = 0;  // log a stale-primary status only once per generation
    Id restored = 0, confirmed = 0, marker = 0, started = 0;
    int good_w = 0, good_h = 0, failed_w = 0, failed_h = 0;

    bool awaiting_copy = false;
    Id ticket() const { return generation.load(std::memory_order_acquire); }
    bool pending() const { return confirmed && confirmed != ticket() && restored != ticket(); }
    bool blocked() const { return pending() || awaiting_copy; }
    bool accepts_input(Id source) const { return !blocked() && source == ticket(); }
    bool expired(Id now) const { return blocked() && now - started >= 3000; }
    bool request(int w, int h) {
        if (w == failed_w && h == failed_h) return false;
        failed_w = failed_h = 0;
        return true;
    }
    void change(Id now) {
        started = now;
        generation.fetch_add(1, std::memory_order_release);
    }
    // On timeout the host restores the previous metrics and untouched pixels.
    // Only a fresh submission may resume the previous primary after rollback.
    void restore(int w, int h, bool require_full = false) {
        awaiting_copy = require_full;
        failed_w = w;
        failed_h = h;
        restored = ticket();
    }
    template<class Copy>
    bool present(Id submitted, Id allocation, int w, int h, int target_w, int target_h, bool full, Copy copy) {
        if (submitted != ticket() || w != target_w || h != target_h) return false;
        if (allocation != submitted && !(restored == submitted && allocation == confirmed)) return false;
        if ((awaiting_copy || (confirmed && confirmed != allocation)) && !full) return false;
        if (!copy(!confirmed || full)) return false;
        awaiting_copy = false;
        if (confirmed != allocation) {
            confirmed = allocation;
            good_w = w;
            good_h = h;
            ++marker;
        }
        return true;
    }
};

}  // namespace pn::win32k
