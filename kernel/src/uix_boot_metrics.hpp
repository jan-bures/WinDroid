#pragma once

#include <string_view>
#include <cstdint>
#include <atomic>

namespace pn::uix_boot {
// UIXMobile's build-15254 resolution qualifier has a finite table and
// falls back to 480x800 for unfamiliar panels. DWM and StartHost initialize
// independently; expose the installed resource-family dimensions only during
// each of their initial direct UIX qualifier queries.
// This is an experimental compatibility response, not a physical mode.
inline bool ascii_equal(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char c = a[i];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != b[i]) return false;
    }
    return true;
}

// callers_of() returns nearest frame first, as " module.dll+RVA". Do not
// accept a partial name, unknown address, or a distant UIX frame through
// another module: those could be asking for the actual display geometry.
inline bool direct_uix_caller(std::string_view frames) {
    while (!frames.empty()) {
        if (frames.front() == ' ') { frames.remove_prefix(1); continue; }
        auto split = frames.find(' ');
        auto frame = frames.substr(0, split);
        auto plus = frame.find('+');
        if (plus == std::string_view::npos || plus == 0 || plus + 1 == frame.size()) return false;
        auto name = frame.substr(0, plus);
        if (ascii_equal(name, "uixmobile.dll")) return true;
        if (!ascii_equal(name, "gdi32.dll") && !ascii_equal(name, "gdi32full.dll") &&
            !ascii_equal(name, "win32u.dll") && !ascii_equal(name, "minuser.dll")) return false;
        frames = split == std::string_view::npos ? std::string_view{} : frames.substr(split + 1);
    }
    return false;
}

inline int bootstrap_cap(bool active, unsigned role, std::uint64_t ticket,
                         std::uint64_t confirmed, bool ending, unsigned index,
                         std::string_view frames, bool start_assets_loaded = false) {
    // DWM stops at its first present. StartHost initializes later, after
    // DWM is already presenting, and stops at its own successful asset open.
    // All non-UIX calls, other processes, other generations and real panel
    // APIs retain their normal physical metrics.
    const bool initializing = role == 1 ? !confirmed : role == 3 && !start_assets_loaded;
    if (!active || !initializing || ticket != 1 || ending ||
        (index != 8 && index != 10) || !direct_uix_caller(frames)) return 0;
    return index == 8 ? 1440 : 2560;
}
// Lab33 tests whether DWM's later direct UIX requests select a missing
// internal layout qualifier even after the verified data file is open.
// Keep the installed UIX family stable for this one boot, only in DWM's
// own directly identified UIX calls. This is not a real panel metric;
// other DWM code and all apps continue to see the actual dimensions.
inline int chrome_qualifier_cap(bool active, unsigned role, std::uint64_t ticket,
                                std::uint64_t confirmed, bool ending, unsigned index,
                                std::string_view frames) {
    if (!active || role != 1 || ticket != 1 || confirmed != 1 || ending ||
        (index != 8 && index != 10) || !direct_uix_caller(frames)) return 0;
    return index == 8 ? 1440 : 2560;
}
// PocketNT starts a separate host process for each guest executable. The
// StartHost qualifier allowance is local to that process and ends when the
// original UIX asset actually opens, not merely when attributes are queried.
inline std::atomic<bool> start_assets_loaded{false};
inline bool start_asset(unsigned role, unsigned directory, bool uix,
                        unsigned width, unsigned height, bool opened) {
    return role == 3 && directory != 0 && uix && width == 1440 && height == 2560 && opened;
}
// After ShellChrome has opened its installed resource family, its own
// application-resolution query can use the real display dimensions. No
// mutation of the registry value, no change to unrelated registry callers.
inline bool direct_chrome_caller(std::string_view frames) {
    while (!frames.empty()) {
        if (frames.front() == ' ') { frames.remove_prefix(1); continue; }
        auto split = frames.find(' ');
        auto frame = frames.substr(0, split);
        auto plus = frame.find('+');
        if (plus == std::string_view::npos || plus == 0 || plus + 1 == frame.size()) return false;
        auto name = frame.substr(0, plus);
        if (ascii_equal(name, "shellchromeapi.dll") || ascii_equal(name, "shellchrome.dll")) return true;
        if (!ascii_equal(name, "ntdll.dll") && !ascii_equal(name, "kernelbase.dll") &&
            !ascii_equal(name, "kernel32.dll") && !ascii_equal(name, "advapi32.dll") &&
            !ascii_equal(name, "sechost.dll")) return false;
        frames = split == std::string_view::npos ? std::string_view{} : frames.substr(split + 1);
    }
    return false;
}
inline std::atomic<bool> chrome_assets_loaded{false};
inline bool chrome_asset(unsigned role, unsigned directory, bool uix,
                         unsigned width, unsigned height, bool opened) {
    return role == 1 && directory != 0 && !uix && width == 1440 && height == 2560 && opened;
}
inline unsigned chrome_layout_value(bool active, unsigned role, bool loaded, bool stock,
                                    unsigned pref, unsigned width, unsigned height, std::string_view frames) {
    if (!active || role != 1 || !loaded || !stock || (pref != 4 && pref != 5) ||
        !direct_chrome_caller(frames)) return 0;
    return pref == 4 ? width : height;
}
} // namespace pn::uix_boot
