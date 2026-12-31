#pragma once

#include <string_view>
#include <cstdint>

namespace pn::uix_boot {
// UIXMobile's build-15254 resolution qualifier has a finite table and
// falls back to 480x800 for unfamiliar panels. Only during DWM's initial
// UIX resource selection, expose the existing resource-family dimensions.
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
                         std::string_view frames) {
    // Do not change any actual mode, monitor/DPI API, desktop bounds, or
    // any application outside the first compositor initialization. No
    // override on stock boot, subsequent generations, or after a present.
    if (!active || role != 1 || ticket != 1 || confirmed || ending ||
        (index != 8 && index != 10) || !direct_uix_caller(frames)) return 0;
    return index == 8 ? 1440 : 2560;
}
} // namespace pn::uix_boot
