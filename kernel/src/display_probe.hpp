#pragma once
#include <unistd.h>
#include <atomic>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <string_view>
#include "log.hpp"

namespace pn {
// One budget per call site per process. No titles, paths, handles or pixels.
// Do not consume the full-present budget on partial updates. These opted-in,
// per-site bounded samples must survive the ordinary verbose log limit.
inline bool display_probe_enabled() {
    static const bool enabled = std::getenv("POCKETNT_DISPLAY_PROBE") != nullptr;
    return enabled;
}
inline bool display_sample(std::atomic<unsigned>& left) {
    unsigned n = left.load(std::memory_order_relaxed);
    while (n && !left.compare_exchange_weak(n, n - 1, std::memory_order_relaxed)) {}
    return n != 0;
}
inline unsigned display_role(std::u16string_view path) {
    const auto name = path.substr(path.find_last_of(u"\\/") + 1);
    auto matches = [&](std::u16string_view target) {
        if (target.size() != name.size()) return false;
        for (size_t i = 0; i < target.size(); ++i) {
            auto ch = name[i];
            if (ch >= u'A' && ch <= u'Z') ch += 32;
            if (ch != target[i]) return false;
        }
        return true;
    };
    return matches(u"dwm.exe") ? 1u : matches(u"sihost.exe") ? 2u : (matches(u"start.exe") || matches(u"starthost.exe")) ? 3u :
           matches(u"systemsettings.phone.exe") ? 4u : matches(u"systemsettingsbroker.exe") ? 5u : 0u;
}
// Only the app-owned Calculator+ in its own package, never arbitrary apps
// with the same executable basename. The path is not emitted in reports.
constexpr bool projection_probe_app(std::u16string_view path) {
    constexpr std::u16string_view suffix = u"\\w10m.calculator\\calculator.exe";
    if (path.size() < suffix.size()) return false;
    path.remove_prefix(path.size() - suffix.size());
    for (size_t i = 0; i < path.size(); ++i) {
        auto ch = path[i];
        if (ch >= u'A' && ch <= u'Z') ch += 32;
        if (ch == u'/') ch = u'\\';
        if (ch != suffix[i]) return false;
    }
    return true;
}
// Fixed public display/graphics API categories. No arbitrary service names,
// arguments, handles or addresses enter the display report.
inline constexpr std::array<std::string_view, 29> compositor_display_calls = {
    "NtUserSetDisplayConfig", "NtUserFunctionalizeDisplayConfig", "NtUserChangeDisplaySettings",
    "NtGdiDdDDIGetDisplayModeList", "NtGdiDdDDIGetDWMVerticalBlankEvent", "NtGdiDdDDIWaitForVerticalBlankEvent",
    "NtGdiDdDDISetSyncRefreshCountWaitTarget", "NtGdiDdDDICheckVidPnExclusiveOwnership", "NtGdiDdDDICheckMonitorPowerState",
    "NtGdiDdDDIGetScanLine", "NtGdiDdDDIGetDeviceState", "NtGdiDdDDIOpenAdapterFromDeviceName",
    "NtGdiDdDDIGetSharedPrimaryHandle", "NtGdiDdDDIGetDisplayModeList2", "NtDCompositionCreateConnection",
    "NtDCompositionCreateDwmChannel", "NtDCompositionCreateChannel", "NtDCompositionGetConnectionBatch",
    "NtDCompositionSubmitDWMBatch", "NtDCompositionCreateAndBindSharedSection", "NtGdiDdDDISetVidPnSourceOwner",
    "NtGdiDdDDISetVidPnSourceOwner1", "NtGdiDdDDISetDisplayMode", "NtGdiDdDDICreateDevice",
    "NtGdiDdDDICreateContext", "NtGdiDdDDIOpenAdapterFromHdc", "NtUserGetDisplayConfigBufferSizes",
    "NtUserQueryDisplayConfig", "NtGdiDdDDIQueryAdapterInfo"
};
constexpr unsigned compositor_display_call(std::string_view name) {
    for (unsigned i = 0; i < compositor_display_calls.size(); ++i)
        if (name == compositor_display_calls[i]) return i + 1;
    return 0;
}
// Only the already implemented, explicitly documented source fields.
constexpr unsigned compositor_display_source_offset(unsigned id) {
    return id == 4 || id == 8 || id == 9 ? 4u : id >= 5 && id <= 7 ? 8u : 0u;
}

// Bounded per-process thread ordinals for correlating own display query paths.
// These are diagnostic categories, not guest handles or thread identifiers.
inline unsigned display_view_thread_slot() {
    static std::atomic<unsigned> next{1};
    static thread_local unsigned slot = next.fetch_add(1, std::memory_order_relaxed);
    return slot <= 32 ? slot : 33;
}
// Match only exact settings, never include registry paths or contents in the report.
inline unsigned scale_preference(std::u16string_view path, std::u16string_view name) {
    auto ends = [](std::u16string_view value, std::u16string_view lower) {
        if (value.size() < lower.size()) return false;
        value.remove_prefix(value.size() - lower.size());
        for (size_t i = 0; i < value.size(); ++i) {
            auto ch = value[i];
            if (ch >= u'A' && ch <= u'Z') ch += 32;
            if (ch != lower[i]) return false;
        }
        return true;
    };
    auto named = [&](std::u16string_view key) { return name.size() == key.size() && ends(name, key); };
    if ((named(u"resolution") || named(u"width") || named(u"height")) &&
        ends(path, u"\\software\\microsoft\\shell\\logicalresolution"))
        return named(u"width") ? 4u : named(u"height") ? 5u : 3u;
    if (named(u"mobilescalesetting") || named(u"legacyappscalefactor")) {
        if (ends(path, u"\\software\\microsoft\\windows\\currentversion\\explorer\\scaling"))
            return named(u"mobilescalesetting") ? 1u : 2u;
    }
    return 0;
}

// Only a system resource DLL with two bounded decimal dimensions. The caller
// already uppercases NT paths for console routing. No user paths in reports.
struct ShellAsset {
    unsigned directory = 0, width = 0, height = 0;
    bool uix = false;
};
inline ShellAsset display_asset(std::u16string_view path, bool keyboard) {
    auto consume = [&](std::u16string_view token) {
        if (path.substr(0, token.size()) != token) return false;
        path.remove_prefix(token.size());
        return true;
    };
    if (!consume(u"\\SYSTEMROOT\\") && !consume(u"\\??\\C:\\WINDOWS\\") &&
        !consume(u"C:\\WINDOWS\\") && !consume(u"\\DEVICE\\HARDDISKVOLUME3\\WINDOWS\\")) return {};
    const unsigned dir = consume(u"SYSTEM32\\") ? 1 : consume(u"SYSARM32\\") ? 2 : 0;
    const bool uix = !keyboard && consume(u"UIXMOBILEASSETS");
    if (!dir) return {};
    if (keyboard ? !consume(u"FINGERKBASSETS") : (!uix && !consume(u"SHELLCHROMEASSETS"))) return {};
    auto dimension = [&]() -> unsigned {
        unsigned n = 0;
        if (path.empty() || path.front() == u'0') return 0;
        while (!path.empty() && path.front() >= u'0' && path.front() <= u'9') {
            n = n * 10 + (path.front() - u'0');
            if (n > 3840) return 0;
            path.remove_prefix(1);
        }
        return n >= 200 ? n : 0;
    };
    const unsigned w = dimension();
    if (!w || !consume(u"X")) return {};
    const unsigned h = dimension();
    if (!h || path != u".DLL") return {};
    return {dir, w, h, uix};
}

// Keep keyboard recognition strictly separate from the existing shell fallback.
inline ShellAsset shell_asset(std::u16string_view path) { return display_asset(path, false); }
inline ShellAsset keyboard_asset(std::u16string_view path) { return display_asset(path, true); }

// Only exact, known system shell modules. Neither the system path nor an
// unrecognized filename is recorded, and this classification grants nothing.
inline unsigned chrome_module(std::u16string_view path) {
    auto consume = [&](std::u16string_view prefix) {
        if (path.substr(0, prefix.size()) != prefix) return false;
        path.remove_prefix(prefix.size());
        return true;
    };
    if (!consume(u"\\SYSTEMROOT\\") && !consume(u"\\??\\C:\\WINDOWS\\") &&
        !consume(u"C:\\WINDOWS\\") && !consume(u"\\DEVICE\\HARDDISKVOLUME3\\WINDOWS\\")) return 0;
    if (!consume(u"SYSTEM32\\") && !consume(u"SYSARM32\\")) return 0;
    constexpr std::u16string_view names[] = {u"FINGERKB.DLL", u"HWRPANEL.DLL", u"INPUTHOST.DLL",
        u"INPUTLOCALEMANAGER.DLL", u"TEXTINPUTFRAMEWORK.DLL", u"MOBILEUI.DLL", u"SHELLCHROME.DLL",
        u"SHELLCHROMEAPI.DLL", u"UIXMOBILE.DLL", u"UIXRENDER.DLL", u"MOBILESHELLCOMPONENTS.DLL"};
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
        if (path == names[i]) return i + 1;
    return 0;
}

// Fixed identities only, independently of install-directory casing. These are
// candidate module basenames, not proof of authenticity or permission to load.
// Never log the path, filename, arguments, or any related account data.
inline unsigned docking_module(std::u16string_view path) {
    const auto name = path.substr(path.find_last_of(u"\\/") + 1);
    constexpr std::u16string_view names[] = {u"dockingcontrollerhost.exe", u"dockingcontroller.exe",
        u"dockingcontroller.dll", u"mobileprojectionmanager.dll", u"docking.virtualinput.dll"};
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        if (name.size() != names[i].size()) continue;
        bool match = true;
        for (size_t j = 0; j < name.size(); ++j) {
            auto ch = name[j];
            if (ch >= u'A' && ch <= u'Z') ch += 32;
            if (ch != names[i][j]) { match = false; break; }
        }
        if (match) return i + 1;
    }
    return 0;
}

// Geometric coverage only: four column centers and eight representative rows
// (including the top and bottom chrome). Never inspect or report pixel values.
// A point is counted only if an actual clipped copy rectangle includes it;
// disjoint dirty rectangles do not falsely count the gap in their union.
inline std::uint32_t damage_grid(int w, int h, int left, int top, int right, int bottom) {
    if (w <= 0 || h <= 0 || w > 3840 || h > 3840 || left >= right || top >= bottom) return 0;
    constexpr int ys[] = {1, 12, 37, 50, 62, 75, 87, 99};
    std::uint32_t mask = 0;
    for (unsigned row = 0; row < 8; ++row) {
        const int y = h * ys[row] / 100;
        if (y < top || y >= bottom) continue;
        for (unsigned col = 0; col < 4; ++col) {
            const int x = w * int(2 * col + 1) / 8;
            if (x >= left && x < right) mask |= std::uint32_t(1) << (row * 4 + col);
        }
    }
    return mask;
}

struct DamageProbe {
    unsigned samples = 0;
    int w = 0, h = 0;
    std::uint32_t covered = 0;
    void reset_geometry() { w = h = 0; covered = 0; }
    void reset() { samples = 0; reset_geometry(); }
    bool observe(int width, int height, std::uint32_t mask) {
        if (width <= 0 || height <= 0 || width > 3840 || height > 3840 || samples >= 16) return false;
        if (w != width || h != height) { w = width; h = height; covered = 0; }
        const auto old = covered;
        covered |= mask;
        // Sample the first four copies even if they reuse the same points;
        // retain late, newly covered regions until the bounded budget ends.
        if (samples >= 4 && covered == old) return false;
        ++samples;
        return true;
    }
};

// Cumulative successful/failed returned calls of registered DWM only.
// Transport operations, not individual visual identities. No argument data.
enum class CompositionOp : unsigned { Batch, Commit, Frame, Updates };
struct CompositionProbe {
    std::array<std::atomic<std::uint64_t>, 8> counters{};
    void record(CompositionOp op, bool good) {
        const auto i = static_cast<unsigned>(op) * 2 + (good ? 0u : 1u);
        if (i < counters.size()) counters[i].fetch_add(1, std::memory_order_relaxed);
    }
    std::array<std::uint64_t, 8> snapshot() const {
        std::array<std::uint64_t, 8> result{};
        for (unsigned i = 0; i < result.size(); ++i)
            result[i] = counters[i].load(std::memory_order_relaxed);
        return result;
    }
};

// Under UserGuard. Checkpoints never change the guest, generation or frame counts.
// Only count successful copies from the registered compositor, including after
// the per-process startup log budgets are exhausted.
struct ProbeFrames {
    unsigned checkpoints = 0, whole = 0, partial = 0;
    int pid = 0;
    unsigned build = 0;
    std::uint64_t generation = 0;
    DamageProbe damage;
    unsigned texture_samples = 0;
    bool texture(int w, int h) {
        if (!checkpoints || texture_samples >= 16 || w < 1 || h < 1 || w > 3840 || h > 3840) return false;
        ++texture_samples;
        return true;
    }
    void copied(int producer, std::uint64_t allocation, bool full, unsigned actual_build) {
        if (producer != pid || allocation != generation || actual_build != build) {
            pid = producer;
            build = actual_build;
            generation = allocation;
            whole = partial = 0;
            damage.reset_geometry();
        }
        ++(full ? whole : partial);
    }
    bool mark() {
        if (checkpoints >= 16) return false;
        ++checkpoints;
        damage.reset();
        texture_samples = 0;
        return true;
    }
};

inline long long display_probe_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
// Host burial threads do not necessarily have a current guest process.
// Only report numeric termination evidence, never the command line.
inline void display_exit(unsigned cause, unsigned pid, unsigned status) {
    if (display_probe_enabled())
        logf("[panel] %lld %d 0 termination %u %u %u", display_probe_ms(), int(getpid()), cause, pid, status);
}
}  // namespace pn

#define PN_DISPLAY_SAMPLE(limit, event, ...) do { \
    static std::atomic<unsigned> remaining{limit}; \
    if (::pn::display_probe_enabled() && ::pn::display_sample(remaining)) \
        ::pn::logf("[panel] %lld %d %u " event, ::pn::display_probe_ms(), static_cast<int>(getpid()), \
                ::pn::display_role(::pn::process().image_path), __VA_ARGS__); \
} while (0)
