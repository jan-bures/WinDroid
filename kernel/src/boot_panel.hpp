#pragma once

#include "display_probe.hpp"
#include <iterator>

namespace pn::boot_panel {
// One profile per kernel launch. Never take a persistent preference or a
// size from the old, fitted framebuffer as a request for this mode.
inline bool permitted(unsigned build, int w, int h, std::string_view request) {
    return build == 15254 && ((w == 1968 && h == 2184 && request == "1968x2184") ||
                              (w == 1080 && h == 2520 && request == "1080x2520") ||
                              (w == 1080 && h == 1920 && request == "1080x1920")); // standard 9:16 control only
}

inline bool active(unsigned build, int w, int h) {
    const char* request = std::getenv("POCKETNT_LAB_BOOT_PANEL");
    return request && display_probe_enabled() && !std::getenv("POCKETNT_LAB_VIEWPORT") &&
           !std::getenv("POCKETNT_READ_SCALE_RANGE") && !std::getenv("POCKETNT_TRIAL_STEP") &&
           permitted(build, w, h, request);
}

// Only Fold trial boots get the real UIX geometry preference. The standard
// 9:16 control and ordinary stock boots remain unchanged.
inline bool uix_native(unsigned build, int w, int h) {
    const char* qualifier = std::getenv("POCKETNT_UIX_QUALIFIER_TRIAL");
    return qualifier && std::string_view(qualifier) == "1" && active(build, w, h) &&
           ((w == 1968 && h == 2184) || (w == 1080 && h == 2520));
}
inline constexpr char16_t uix_key[] = u"\\REGISTRY\\MACHINE\\Software\\Microsoft\\UIX";
inline constexpr const char16_t* uix_names[] = {
    u"ResolutionOverrideWidth", u"ResolutionOverrideHeight", u"PixelsPerViewPixelOverride"
};
inline bool same_name(std::u16string_view a, std::u16string_view b) {
    if (a.size() != b.size()) return false;
    auto lower = [](char16_t ch) { return ch >= u'A' && ch <= u'Z' ? ch + 32 : int(ch); };
    for (size_t i = 0; i < a.size(); ++i) if (lower(a[i]) != lower(b[i])) return false;
    return true;
}
inline unsigned uix_preference(std::u16string_view key, std::u16string_view name) {
    if (!same_name(key, uix_key)) return 0;
    for (unsigned i = 0; i < std::size(uix_names); ++i) if (same_name(name, uix_names[i])) return i + 1;
    return 0;
}
// Classifier for the Lab55 density-only control fixture.
inline bool uix_temporary(std::u16string_view key, std::u16string_view name) {
    return uix_preference(key, name) == 3;
}
// The original Start setting counts small tile columns (six on the
// phone's "Show more tiles" layout). Only the explicit inner profile uses
// the larger grid. Stock and cover retain their own prior setting.
inline constexpr char16_t tile_key[] = u"\\REGISTRY\\MACHINE\\Software\\Microsoft\\Shell\\Start";
inline constexpr char16_t tile_name[] = u"TileColumnSize";
inline bool tile_preference(std::u16string_view key,std::u16string_view name) {
    return same_name(key,tile_key) && same_name(name,tile_name);
}
inline bool tablet_start(unsigned build,int w,int h) {
    return w == 1968 && h == 2184 && uix_native(build,w,h);
}
inline constexpr unsigned tablet_columns = 12;
inline constexpr char16_t selector[] = u"\\REGISTRY\\MACHINE\\Software\\Microsoft\\Shell\\LogicalResolution";

inline bool stock(unsigned type, const unsigned char* bytes, size_t count, unsigned expected) {
    return type == 4 && count == 4 && bytes && bytes[0] == (expected & 255) &&
           bytes[1] == (expected >> 8) && bytes[2] == 0 && bytes[3] == 0;
}

// Let Windows keep its own selector and update it normally. Resolution
// preferences written by the trial must expire with this registry session.
inline bool temporary(std::u16string_view key, std::u16string_view name) {
    if (key.size() != std::size(selector) - 1) return false;
    for (size_t i = 0; i < key.size(); ++i) {
        const auto lower = [](char16_t ch) { return ch >= u'A' && ch <= u'Z' ? ch + 32 : int(ch); };
        if (lower(key[i]) != lower(selector[i])) return false;
    }
    const unsigned pref = scale_preference(key, name);
    return pref >= 3 && pref <= 5;
}
} // namespace pn::boot_panel
