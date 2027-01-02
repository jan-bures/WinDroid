#pragma once
#include <atomic>
#include <cstdint>
#include <memory>

namespace pn::win32k {

// MS-ERREF. A present that crossed a live desktop mode change gives
// the compositor a chance to re-query the output and rebuild its chain.
constexpr std::uint32_t kPresentModeChanged = 0xC01E0005;
enum class Transition { Requery, Reject, Copy };

// The virtual panel advertises one mode. SetDisplayMode binds the primary for
// that mode, it cannot silently change the host's requested dimensions.
struct PrimaryMode {
    std::uint64_t generation, bytes;
    std::uint32_t device, width, height, pitch, format;

    bool fits(std::uint64_t current, std::uint32_t owner, int w, int h) const {
        if (!device || device != owner || generation != current || w <= 0 || h <= 0 ||
            width != static_cast<std::uint32_t>(w) || height != static_cast<std::uint32_t>(h)) return false;
        const bool bgra = format == 87 || format == 88 || (format >= 90 && format <= 93);
        const bool rgba = format >= 27 && format <= 29;
        return (bgra || rgba) && pitch >= 4ull * width && pitch % 4 == 0 &&
               bytes >= std::uint64_t(height - 1) * pitch + 4ull * width;
    }
};

// One per process, under UserGuard except the serial captured before the GPU
// wait. Never keep a destroyed primary alive or rely on recyclable handles.
template<class Allocation>
struct PrimaryBinding {
    std::weak_ptr<Allocation> selected;
    std::atomic<std::uint64_t> serial{0};

    bool bind(const std::shared_ptr<Allocation>& object, const PrimaryMode& mode,
              std::uint64_t current, std::uint32_t device, int w, int h) {
        if (!object || !mode.fits(current, device, w, h)) return false;
        selected = object;
        serial.fetch_add(1, std::memory_order_release);
        return true;
    }

    // Called only for a pending Mobile switch, with the lock held.
    Transition check(bool compositor, bool expired, std::uint64_t confirmed, std::uint64_t current,
                     std::uint64_t generation, std::uint64_t submission, const Allocation* object) const {
        if (!compositor || expired) return Transition::Reject;
        if (generation == confirmed && generation != current) return Transition::Requery;
        if (generation != current || !matches(submission, object)) return Transition::Reject;
        return Transition::Copy;
    }

    // Stock flips can rotate through back buffers on the selected device.
    // This exception is only for a return to the untouched, confirmed mode.
    bool stock_source(std::uint64_t submission, const PrimaryMode& mode,
                      std::uint64_t confirmed, std::uint64_t ticket, int w, int h) const {
        auto front = selected.lock();
        if (!front || !submission || submission != serial.load(std::memory_order_acquire) ||
            (mode.generation != confirmed && mode.generation != ticket) ||
            front->generation != mode.generation) return false;
        return mode.fits(front->generation, front->device, w, h);
    }

    bool matches(std::uint64_t submission, const Allocation* object) const {
        return object && submission && submission == serial.load(std::memory_order_acquire) &&
               selected.lock().get() == object;
    }
};

struct LayoutChange {
    std::uint64_t generation;
    std::uint32_t dimensions;
    static constexpr std::uint32_t message = 0x7e, bits = 32; // WM_DISPLAYCHANGE

    static LayoutChange for_screen(std::uint64_t id, int w, int h) {
        return {id, static_cast<std::uint32_t>(w) | (static_cast<std::uint32_t>(h) << 16)};
    }

    template<class Deliver>
    bool deliver(std::uint64_t current, Deliver callback) const {
        if (!generation || generation != current) return false;
        callback(message, bits, dimensions);
        return true;
    }
};
}  // namespace pn::win32k
