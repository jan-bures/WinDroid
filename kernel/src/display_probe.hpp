#pragma once
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <string_view>
#include "log.hpp"

namespace pn {
// One budget per call site per process. No titles, paths, handles or pixels.
// Do not consume the full-present budget on partial updates.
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
    return matches(u"dwm.exe") ? 1u : matches(u"sihost.exe") ? 2u : matches(u"start.exe") ? 3u : 0u;
}
inline long long display_probe_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
}  // namespace pn

#define PN_DISPLAY_SAMPLE(limit, event, ...) do { \
    static std::atomic<unsigned> remaining{limit}; \
    if (::pn::display_probe_enabled() && ::pn::display_sample(remaining)) \
        PN_INFO("[panel] %lld %d %u " event, ::pn::display_probe_ms(), static_cast<int>(getpid()), \
                ::pn::display_role(::pn::process().image_path), __VA_ARGS__); \
} while (0)
