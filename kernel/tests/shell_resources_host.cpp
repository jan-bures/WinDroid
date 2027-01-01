#include "../src/shell_resources.hpp"
#include "../src/boot_panel.hpp"
#include <cassert>
#include <cstdio>
using namespace pn;
using namespace pn::resources;
int main() {
    assert(boot_panel::permitted(15254,1968,2184,"1968x2184"));
    assert(boot_panel::permitted(15254,1080,2520,"1080x2520"));
    assert(boot_panel::permitted(15254,1080,1920,"1080x1920"));
    assert(!boot_panel::permitted(15254,1080,1920,"1080x2520"));
    assert(!boot_panel::permitted(15254,1080,1921,"1080x1921"));
    assert(!boot_panel::permitted(15254,1440,2560,"1968x2184"));
    assert(!boot_panel::permitted(15254,1968,2184,"1080x2520"));
    assert(!boot_panel::permitted(15254,1229,2184,"1229x2184"));
    assert(!boot_panel::permitted(15254,1968,2184,"1968x2184 "));
    assert(!boot_panel::permitted(15255,1968,2184,"1968x2184"));
    constexpr auto key = u"\\REGISTRY\\MACHINE\\Software\\Microsoft\\Shell\\LogicalResolution";
    for (auto name : {u"Width",u"HEIGHT",u"Resolution"}) assert(boot_panel::temporary(key,name));
    assert(!boot_panel::temporary(key,u"Width2"));
    assert(boot_panel::uix_preference(boot_panel::uix_key,u"RESOLUTIONOVERRIDEWIDTH") == 1);
    assert(boot_panel::uix_preference(boot_panel::uix_key,u"ResolutionOverrideHeight") == 2);
    assert(boot_panel::uix_preference(boot_panel::uix_key,u"PixelsPerViewPixelOverride") == 3);
    assert(!boot_panel::uix_preference(boot_panel::uix_key,u"WatchDogFailFast"));
    assert(boot_panel::uix_temporary(boot_panel::uix_key,u"PixelsPerViewPixelOverride"));
    assert(!boot_panel::uix_temporary(boot_panel::uix_key,u"ResolutionOverrideWidth"));
    assert(!boot_panel::uix_temporary(boot_panel::uix_key,u"ResolutionOverrideHeight"));
    assert(!boot_panel::uix_temporary(boot_panel::uix_key,u"WatchDogFailFast"));
    assert(boot_panel::tile_preference(boot_panel::tile_key,u"TILECOLUMNSIZE"));
    assert(!boot_panel::tile_preference(boot_panel::uix_key,u"TileColumnSize"));
    assert(!boot_panel::tile_preference(boot_panel::tile_key,u"TileColumnSize2"));
    assert(boot_panel::quick_count_preference(boot_panel::quick_shell_key,u"PINNEDQUICKACTIONSLOTCOUNT")==1);
    assert(boot_panel::quick_count_preference(boot_panel::quick_settings_key,u"AllowedQuickSettingsElements")==2);
    assert(!boot_panel::quick_count_preference(boot_panel::quick_settings_key,u"PinnedQuickActionSlotCount"));
    assert(boot_panel::quick_pin_path(u"\\REGISTRY\\USER\\S-1-5-21-1\\Control Panel\\Quick Actions\\Pinned"));
    assert(boot_panel::quick_pin_path(u"\\REGISTRY\\USER\\.DEFAULT\\Control Panel\\Quick Actions\\Control Center\\Unpinned\\1"));
    assert(!boot_panel::quick_pin_path(u"\\REGISTRY\\USER\\S-1-5-21-1\\Control Panel\\Quick Actions\\PinnedElsewhere"));
    assert(!boot_panel::quick_pin_path(u"\\REGISTRY\\MACHINE\\Control Panel\\Quick Actions\\Pinned"));
    assert(!boot_panel::quick_pin_path(u"\\REGISTRY\\USER\\S-1-5-21-1\\Control Panel\\Quick Actions\\Other"));
    assert(!boot_panel::uix_preference(key,u"ResolutionOverrideWidth"));
    assert(!boot_panel::uix_preference(u"\\REGISTRY\\USER\\Software\\Microsoft\\UIX",u"ResolutionOverrideWidth"));
    assert(!boot_panel::temporary(u"\\Software\\Microsoft\\Shell\\LogicalResolution2",u"Width"));
    assert(!boot_panel::temporary(u"\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Scaling",u"MobileScaleSetting"));
    assert(!boot_panel::temporary(u"\\REGISTRY\\USER\\Software\\Microsoft\\Shell\\LogicalResolution",u"Width"));
    const unsigned char width[] = {160,5,0,0};
    assert(boot_panel::stock(4,width,4,1440));
    assert(!boot_panel::stock(4,width,4,2560));
    assert(!boot_panel::stock(3,width,4,1440));
    assert(!boot_panel::stock(4,width,2,1440));
    assert(!boot_panel::stock(4,nullptr,4,1440));
    constexpr auto path = u"\\SYSTEMROOT\\SYSTEM32\\UIXMOBILEASSETS480X800.DLL";
    const auto a = shell_asset(path);
    assert(a.uix && a.directory == 1);
    assert(sibling(path, a) == u"\\SYSTEMROOT\\SYSTEM32\\UIXMobileAssets1440x2560.dll");
    assert(eligible(a, 1968, 2184, 0x120089, 0x60));
    assert(eligible(a, 1080, 2520, 0x80000000, 0));
    assert(!eligible(a, 1440, 2560, 1, 0));
    assert(!eligible(a, 1080, 1920, 1, 0));
    assert(eligible_boot(a, 1080, 1920, 1, 0));
    assert(!eligible_boot(a, 1080, 1921, 1, 0));
    assert(!eligible_boot(a, 1080, 1920, 3, 0));
    assert(!eligible_boot(a, 1080, 1920, 1, 0x1000));
    assert(!eligible(a, 1968, 2184, 1, 0x1000)); // delete on close
    for (unsigned extra : {2, 4, 32, 0x10000, 0x2000000, 0x40000000})
        assert(!eligible(a, 1968, 2184, 1 | extra, 0));
    auto b = shell_asset(u"\\SYSTEMROOT\\SYSARM32\\SHELLCHROMEASSETS1968X2184.DLL");
    assert(!b.uix && eligible(b, 1968, 2184, 1, 0));
    assert(!eligible(b, 1080, 2520, 1, 0));
    assert(!eligible({1,480,800}, 1968, 2184, 1, 0));
    assert(!eligible(shell_asset(u"\\SYSTEMROOT\\SYSTEM32\\OTHER\\UIXMOBILEASSETS480X800.DLL"), 1968, 2184, 1, 0));
    auto f = std::tmpfile();
    assert(f);
    int fd = fileno(f);
    assert(write(fd, "abc", 3) == 3);
    constexpr auto digest = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    assert(matches(fd, 3, digest) && lseek(fd, 0, SEEK_CUR) == 3);
    assert(!matches(fd, 4, digest) && !verified(fd, a));
    assert(pwrite(fd, "x", 1, 2) == 1 && !matches(fd, 3, digest));
    fclose(f);
}
