#pragma once
#include "display_probe.hpp"
#include <string>

namespace pn::resources {
// Test host only. A selector for a sibling data file, never a general path rewrite.
inline bool eligible(ShellAsset a, unsigned w, unsigned h, unsigned access, unsigned options) {
    constexpr unsigned read = 0x80120089;  // GENERIC_READ | FILE_GENERIC_READ
    constexpr unsigned flags = 0x70;       // synchronous I/O, non-directory
    if (!(access & 0x80000001) || (access & ~read) || (options & ~flags)) return false;
    if (!((w == 1080 && h == 2520) || (w == 1968 && h == 2184))) return false;
    return a.directory && ((a.width == w && a.height == h) ||
                           (a.uix && a.width == 480 && a.height == 800));
}

inline std::u16string sibling(std::u16string_view path, ShellAsset a) {
    std::u16string out(path.substr(0, path.find_last_of(u'\\') + 1));
    out += a.uix ? u"UIXMobileAssets1440x2560.dll" : u"ShellChromeAssets1440x2560.dll";
    return out;
}
}  // namespace pn::resources

#ifdef POCKETNT_TEST_RESOURCES
#include <openssl/evp.h>
#include <sys/stat.h>
#include <memory>

namespace pn::resources {
// Exact data-only resources from the inspected 15254 image. Verify the same
// open file descriptor after normal NT access and sharing checks. No seeking.
inline bool matches(int fd, size_t bytes, std::string_view digest) {
    struct stat sb{};
    if (fstat(fd, &sb) || !S_ISREG(sb.st_mode) || size_t(sb.st_size) != bytes || digest.size() != 64) return false;
    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!ctx || !EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr)) return false;
    unsigned char buf[4096];
    for (size_t offset = 0; offset < bytes;) {
        auto n = pread(fd, buf, sizeof(buf), offset);
        if (n <= 0 || size_t(n) > bytes - offset || !EVP_DigestUpdate(ctx.get(), buf, n)) return false;
        offset += n;
    }
    unsigned len = 0;
    if (!EVP_DigestFinal_ex(ctx.get(), buf, &len) || len != 32) return false;
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned i = 0; i < len; ++i)
        if (digest[2*i] != hex[buf[i] >> 4] || digest[2*i+1] != hex[buf[i] & 15]) return false;
    return true;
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
