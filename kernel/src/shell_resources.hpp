#pragma once
#include "display_probe.hpp"
#include "win32k/live_trial.hpp"
#include <string>

namespace pn::resources {
// Explicit display trials only. A selector for a sibling data file, never a general path rewrite.
// FILE_OPEN of an existing read-only file ignores FILE_ATTRIBUTE_NORMAL.
// This does not permit any create/overwrite or permission-changing attribute.
inline bool ordinary_open_attributes(unsigned attributes) { return attributes == 0 || attributes == 0x80; }
inline bool ordinary_read_for_mode(ShellAsset a, unsigned w, unsigned h, unsigned access, unsigned options) {
    constexpr unsigned read = 0x80120089;  // GENERIC_READ | FILE_GENERIC_READ
    constexpr unsigned flags = 0x70;       // synchronous I/O, non-directory
    if (!(access & 0x80000001) || (access & ~read) || (options & ~flags)) return false;
    return a.directory && ((a.width == w && a.height == h) ||
                           (a.uix && a.width == 480 && a.height == 800));
}

inline bool eligible(ShellAsset a, unsigned w, unsigned h, unsigned access, unsigned options) {
    return win32k::fold_size(w, h) && ordinary_read_for_mode(a, w, h, access, options);
}

// The canonical 9:16 control is boot-only. Live sizes remain unchanged.
inline bool eligible_boot(ShellAsset a, unsigned w, unsigned h, unsigned access, unsigned options) {
    return (win32k::fold_size(w, h) || (w == 1080 && h == 1920)) &&
           ordinary_read_for_mode(a, w, h, access, options);
}

// FILE_DISALLOW_EXCLUSIVE requires a write-access check only when the
// caller omits FILE_SHARE_READ. The observed read-shared open already
// meets that condition; never normalize this flag on exclusive opens.
// Keep the original options on the actual open. This helper is limited
// to the existing one-boot, verified read-only data-resource trial.
inline bool eligible_boot_open(ShellAsset a, unsigned w, unsigned h, unsigned access,
                                unsigned options, unsigned share) {
    constexpr unsigned disallow_exclusive = 0x20000;
    if (!(share & 1) || (share & 2)) return false;
    return eligible_boot(a, w, h, access, options & ~disallow_exclusive);
}

inline std::u16string sibling(std::u16string_view path, ShellAsset a) {
    std::u16string out(path.substr(0, path.find_last_of(u'\\') + 1));
    out += a.uix ? u"UIXMobileAssets1440x2560.dll" : u"ShellChromeAssets1440x2560.dll";
    return out;
}
}  // namespace pn::resources

#ifdef POCKETNT_TEST_RESOURCES
#include <sys/stat.h>
extern "C" bool resource_matches(int fd, size_t bytes, const char* digest);

namespace pn::resources {
// Exact data-only resources from the inspected 15254 image. Verify the same
// open file descriptor after normal NT access and sharing checks. No seeking.
inline bool matches(int fd, size_t bytes, std::string_view digest) {
    struct stat sb{};
    if (fstat(fd, &sb) || !S_ISREG(sb.st_mode) || size_t(sb.st_size) != bytes || digest.size() != 64) return false;
    return resource_matches(fd, bytes, digest.data());
}
inline bool verified(int fd, ShellAsset a) {
    if (a.directory != 1 && a.directory != 2) return false;
    if (a.uix) return matches(fd, 2703360, a.directory == 1 ?
        "5eea331a68007aecae763ea295a456ea0f42411aae946af7dc47c3ffe82954fb" :
        "28e799e75ea30d46810abfd7ca75791fce00ab17ff1623429d98dbc980129e36");
    return matches(fd, 249856, a.directory == 1 ?
        "d7ec0ab4caa2e36ce18e1172635ec9e7452a89dba6c5b79db3fcad17e4f355c9" :
        "0fac36696cc227a55f469844084d31b7d1fb79499ea3783b4eef1264e90b88e8");
}
}  // namespace pn::resources
#endif
