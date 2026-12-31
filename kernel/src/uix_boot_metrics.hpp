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

// Debug-only numeric classification for DWM display calls. Do not retain
// addresses, paths, or unknown module names. Skip only known GDI wrappers.
struct CapCallers { unsigned first = 0, second = 0; };
inline CapCallers cap_callers(std::string_view frames) {
    CapCallers result;
    unsigned seen = 0;
    while (!frames.empty() && seen < 2) {
        if (frames.front() == ' ') { frames.remove_prefix(1); continue; }
        auto split = frames.find(' ');
        auto frame = frames.substr(0, split);
        frames = split == std::string_view::npos ? std::string_view{} : frames.substr(split + 1);
        auto plus = frame.find('+');
        if (plus == std::string_view::npos || plus == 0 || plus + 1 == frame.size()) break;
        auto name = frame.substr(0, plus);
        if (ascii_equal(name, "gdi32.dll") || ascii_equal(name, "gdi32full.dll") ||
            ascii_equal(name, "win32u.dll") || ascii_equal(name, "minuser.dll")) continue;
        unsigned code = ascii_equal(name, "uixmobile.dll") ? 1 :
                        ascii_equal(name, "shellchrome.dll") ? 2 :
                        ascii_equal(name, "shellchromeapi.dll") ? 3 :
                        ascii_equal(name, "mobileui.dll") ? 4 :
                        ascii_equal(name, "uixrender.dll") ? 5 :
                        ascii_equal(name, "dwmmobile.dll") ? 6 :
                        ascii_equal(name, "dwmcore.dll") ? 7 :
                        ascii_equal(name, "mobileshellcomponents.dll") ? 8 :
                        ascii_equal(name, "dwm.exe") ? 9 : 0;
        if (seen++ == 0) result.first = code; else result.second = code;
    }
    return result;
}

// GPU-mode diagnostics only: nearest two recognized non-wrapper frames and
// a bit set of known graphics/shell modules across at most nine frames.
// Never emit unknown names, raw addresses, paths or stack strings.
struct GraphicsCallers { unsigned first = 0, second = 0, seen = 0; };
inline GraphicsCallers graphics_callers(std::string_view frames) {
    constexpr std::string_view known[] = {"dxgi.dll", "d3d11.dll", "d3d10warp.dll",
        "dwmcore.dll", "dwmmobile.dll", "mobileui.dll", "uixrender.dll", "uixmobile.dll",
        "shellchrome.dll", "dcomp.dll", "dwm.exe", "pntd3d.dll"};
    GraphicsCallers result;
    unsigned order = 0;
    for (unsigned n = 0; n < 9 && !frames.empty();) {
        if (frames.front() == ' ') { frames.remove_prefix(1); continue; }
        ++n;
        auto split = frames.find(' ');
        auto frame = frames.substr(0, split);
        frames = split == std::string_view::npos ? std::string_view{} : frames.substr(split + 1);
        auto plus = frame.find('+');
        if (plus == std::string_view::npos || plus == 0 || plus + 1 == frame.size()) continue;
        auto name = frame.substr(0, plus);
        if (ascii_equal(name, "gdi32.dll") || ascii_equal(name, "gdi32full.dll") ||
            ascii_equal(name, "win32u.dll") || ascii_equal(name, "minuser.dll") ||
            ascii_equal(name, "ntdll.dll")) continue;
        for (unsigned i = 0; i < sizeof(known) / sizeof(known[0]); ++i) {
            if (!ascii_equal(name, known[i])) continue;
            const unsigned code = i + 1;
            result.seen |= 1u << i;
            if (order == 0) result.first = code;
            else if (order == 1) result.second = code;
            ++order;
            break;
        }
    }
    return result;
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
