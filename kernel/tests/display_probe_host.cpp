#include "../src/display_probe.hpp"
#include "../src/uix_boot_metrics.hpp"
#include "../src/shell_resources.hpp"
#include "../src/emulator_counter.hpp"
#include <cassert>
#include <thread>
#include <string>
#include <vector>
int main() {
    using namespace pn::emulator_counter;
    for (unsigned r = 0; r < 32; ++r) assert(replacement(pmccntr | r) == (cntvct | r));
    assert(replacement(cntvct | 7) == (cntvct | 7));
    assert(replacement(0xD51B9D00u) == 0xD51B9D00u); // MSR is not a read
    assert(replacement(0xD53B9E00u) == 0xD53B9E00u); // other registers are unchanged
    const std::uint32_t code[] = {pmccntr | 3, 0x58000040, 0xD503201F, pmccntr | 4, pmccntr | 5,
                                  pmccntr | 6, 0xD503201F, pmccntr | 7};
    // LDR literal at word 1 points to word 3; skip the conservative 16-byte range.
    assert((sites(code, std::size(code)) == std::vector<std::size_t>{0, 7}));
    const std::uint32_t backwards[] = {pmccntr | 3, 0xD503201F, 0x58FFFFC0, 0xD503201F, pmccntr | 4};
    assert((sites(backwards, std::size(backwards)) == std::vector<std::size_t>{4}));

    static_assert(pn::projection_probe_app(u"C:\\Programs\\W10M\\W10M.Calculator\\calculator.exe"));
    static_assert(pn::projection_probe_app(u"C:/PROGRAMS/W10M/W10M.CALCULATOR/CALCULATOR.EXE"));
    static_assert(!pn::projection_probe_app(u"calculator.exe"));
    static_assert(!pn::projection_probe_app(u"C:\\OtherW10M.Calculator\\calculator.exe"));
    static_assert(!pn::projection_probe_app(u"C:\\W10M.Calculator\\calculator.exe.old"));
    static_assert(pn::compositor_display_call("NtGdiDdDDIGetDisplayModeList") == 4);
    static_assert(pn::compositor_display_call("NtGdiDdDDIGetDWMVerticalBlankEvent") == 5);
    static_assert(pn::compositor_display_call("NtDCompositionCreateConnection") == 15);
    static_assert(pn::compositor_display_call("NtGdiDdDDIQueryAdapterInfo") == 29);
    static_assert(!pn::compositor_display_call("NtGdiDdDDIGetDisplayModeList private"));
    static_assert(!pn::compositor_display_call("NtOpenProcess"));
    static_assert(pn::compositor_display_source_offset(4) == 4 && pn::compositor_display_source_offset(5) == 8);
    static_assert(pn::compositor_display_source_offset(8) == 4 && !pn::compositor_display_source_offset(15));
    using pn::uix_boot::bootstrap_cap;
    constexpr auto uix = " win32u.dll+44 GDI32.dll+12 UIXMobile.dll+abcd MobileUI.dll+23";
    const auto direct = pn::uix_boot::cap_callers(uix);
    assert(direct.first == 1 && direct.second == 4);
    const auto chrome_caller = pn::uix_boot::cap_callers(" GDI32.dll+12 ShellChromeAPI.dll+1 ShellChrome.dll+2");
    assert(chrome_caller.first == 3 && chrome_caller.second == 2);
    const auto unknown = pn::uix_boot::cap_callers(" GDI32.dll+1 unknown.dll+1 MobileUI.dll+2");
    assert(unknown.first == 0 && unknown.second == 4);
    assert(pn::uix_boot::cap_callers(" not-a-module").first == 0);
    const auto graphics = pn::uix_boot::graphics_callers(" GDI32.dll+12 dxgi.dll+11 D3D11.DLL+2 unknown.dll+3 dwmcore.dll+99");
    assert(graphics.first == 1 && graphics.second == 2 && graphics.seen == (1u | 2u | 8u));
    const auto projection = pn::uix_boot::graphics_callers(" ntdll.dll+12 DisplayManager.dll+1 MobileProjectionManager.dll+2 ShellChromeAPI.dll+3");
    assert(projection.first == 13 && projection.second == 14 && projection.seen == (4096u | 8192u | 16384u));
    const auto unknown_graphics = pn::uix_boot::graphics_callers(" private+12 fake_dxgi.dll+22 no-plus");
    assert(!unknown_graphics.first && !unknown_graphics.second && !unknown_graphics.seen);

    assert(bootstrap_cap(true, 1, 1, 0, false, 8, uix) == 1440);
    assert(bootstrap_cap(true, 1, 1, 0, false, 10, uix) == 2560);
    assert(!bootstrap_cap(false, 1, 1, 0, false, 8, uix));
    assert(!bootstrap_cap(true, 2, 1, 0, false, 8, uix));
    // StartHost launches after DWM is already presenting. Its own original
    // UIX asset open, and not the compositor's first frame, ends its allowance.
    assert(bootstrap_cap(true, 3, 1, 1, false, 8, uix) == 1440);
    assert(bootstrap_cap(true, 3, 1, 1, false, 10, uix) == 2560);
    assert(!bootstrap_cap(true, 3, 1, 1, false, 8, uix, true));
    assert(!bootstrap_cap(true, 3, 2, 1, false, 8, uix));
    assert(!bootstrap_cap(true, 3, 1, 1, true, 8, uix));
    assert(!bootstrap_cap(true, 3, 1, 1, false, 8, " gdi32.dll+1 App.dll+2 UIXMobile.dll+3"));
    assert(!bootstrap_cap(true, 0, 1, 1, false, 8, uix));
    assert(pn::uix_boot::start_asset(3, 1, true, 1440, 2560, true));
    assert(!pn::uix_boot::start_asset(1, 1, true, 1440, 2560, true));
    assert(!pn::uix_boot::start_asset(3, 1, false, 1440, 2560, true));
    assert(!pn::uix_boot::start_asset(3, 1, true, 480, 800, true));
    assert(!pn::uix_boot::start_asset(3, 1, true, 1440, 2560, false));
    assert(pn::resources::ordinary_open_attributes(0));
    assert(pn::resources::ordinary_open_attributes(0x80));
    for (unsigned invalid : {1u, 2u, 4u, 0x10u, 0x20u, 0x81u, 0x100u, 0x1000u})
        assert(!pn::resources::ordinary_open_attributes(invalid));
    // Existing strict read-only access option validation must still win.
    const pn::ShellAsset data_asset{1, 1968, 2184, false};
    assert(pn::resources::eligible(data_asset, 1968, 2184, 0x120089, 0x60));
    assert(!pn::resources::eligible(data_asset, 1968, 2184, 0x120089 | 0x20, 0x60));
    assert(!pn::resources::eligible(data_asset, 1968, 2184, 0x120089 | 2, 0x60));
    assert(!pn::resources::eligible(data_asset, 1968, 2184, 0x120089, 0x1000));
    // Observed Lab31: GENERIC_READ | SYNCHRONIZE | READ_ATTRIBUTES,
    // FILE_SHARE_READ | FILE_SHARE_DELETE, and DISALLOW_EXCLUSIVE.
    constexpr unsigned observed_access = 0x80100080, observed_options = 0x20060;
    assert(!pn::resources::eligible(data_asset, 1968, 2184, observed_access, observed_options));
    assert(pn::resources::eligible_boot_open(data_asset, 1968, 2184, observed_access, observed_options, 5));
    for (unsigned share : {0u, 2u, 3u, 4u, 6u, 7u})
        assert(!pn::resources::eligible_boot_open(data_asset, 1968, 2184, observed_access, observed_options, share));
    for (unsigned flag : {0x20u, 2u, 0x10000u, 0x40000000u, 0x10000000u})
        assert(!pn::resources::eligible_boot_open(data_asset, 1968, 2184, observed_access | flag, observed_options, 5));
    for (unsigned flag : {0x1000u, 0x4000u, 0x200000u, 0x10000u})
        assert(!pn::resources::eligible_boot_open(data_asset, 1968, 2184, observed_access, observed_options | flag, 5));
    assert(!pn::resources::eligible_boot_open(data_asset, 1080, 2520, observed_access, observed_options, 5));
    const pn::ShellAsset control_asset{1, 1080, 1920, false};
    assert(!pn::resources::eligible(control_asset, 1080, 1920, 1, 0));
    assert(pn::resources::eligible_boot_open(control_asset, 1080, 1920, observed_access, observed_options, 5));
    assert(!pn::resources::eligible_boot_open(control_asset, 1080, 1920, observed_access | 2, observed_options, 5));
    assert(!pn::resources::eligible_boot_open(control_asset, 1080, 1920, observed_access, observed_options, 3));
    assert(pn::uix_boot::chrome_callers(" GDI32.dll+12 FingerKB.dll+1 unknown.dll+2 UIXMobile.dll+3") == (1u | 256u));
    assert(pn::uix_boot::chrome_callers(" fake_FingerKB.dll+12 inputhost.dll+1 ShellChrome.dll+3") == (4u | 64u));
    assert(!pn::uix_boot::chrome_callers(" private+12 fake_x.dll+22 no-plus"));
    assert(pn::chrome_module(u"\\??\\C:\\WINDOWS\\SYSTEM32\\FINGERKB.DLL") == 1);
    assert(pn::chrome_module(u"\\SYSTEMROOT\\SYSARM32\\SHELLCHROME.DLL") == 7);
    assert(!pn::chrome_module(u"C:\\PRIVATE\\SYSTEM32\\FINGERKB.DLL"));
    assert(!pn::chrome_module(u"C:\\WINDOWS\\SYSTEM32\\FAKE_FINGERKB.DLL"));
    assert(!pn::chrome_module(u"C:\\WINDOWS\\SYSTEM32\\SUB\\FINGERKB.DLL"));
    assert(pn::docking_module(u"C:\\Programs\\WindowsApps\\Package\\DockingControllerHost.exe") == 1);
    assert(pn::docking_module(u"C:\\Windows\\DockingController\\DOCKINGCONTROLLER.EXE") == 2);
    assert(pn::docking_module(u"C:\\Windows\\DockingController\\DockingController.dll") == 3);
    assert(pn::docking_module(u"\\SYSTEMROOT\\System32\\MobileProjectionManager.dll") == 4);
    assert(pn::docking_module(u"C:\\Windows\\SysArm32\\Docking.VirtualInput.dll") == 5);
    assert(!pn::docking_module(u"C:\\Other\\fake_DockingControllerHost.exe"));
    assert(!pn::docking_module(u"C:\\Other\\DockingController.dll.bak"));
    assert(!pn::docking_module(u"C:\\Other\\DockingControllerHost.exe\\other"));
    assert(!bootstrap_cap(true, 1, 2, 0, false, 8, uix));
    assert(!bootstrap_cap(true, 1, 1, 1, false, 8, uix));
    assert(!bootstrap_cap(true, 1, 1, 0, true, 8, uix));
    assert(!bootstrap_cap(true, 1, 1, 0, false, 117, uix));
    assert(!bootstrap_cap(true, 1, 1, 0, false, 8, " gdi32.dll+1 App.dll+2 UIXMobile.dll+3"));
    assert(!bootstrap_cap(true, 1, 1, 0, false, 8, " 123456 UIXMobile.dll+3"));
    assert(!bootstrap_cap(true, 1, 1, 0, false, 8, " otherUIXMobile.dll+1"));

    assert(pn::display_role(u"C:\\Windows\\System32\\DWM.EXE") == 1);
    assert(pn::display_role(u"siHost.exe") == 2);
    assert(pn::display_role(u"C:\\Programs\\Start\\starthost.exe") == 3);
    assert(pn::display_role(u"other-dwm.exe") == 0);
    assert(pn::display_role(u"SystemSettings.Phone.exe") == 4);
    assert(pn::display_role(u"SystemSettingsBroker.exe") == 5);
    constexpr auto key = u"\\REGISTRY\\USER\\example\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Scaling";
    assert(pn::scale_preference(key, u"MobileScaleSetting") == 1);
    assert(pn::scale_preference(key, u"LegacyAppScaleFactor") == 2);
    assert(pn::scale_preference(u"\\SOFTWARE\\Microsoft\\Shell\\LogicalResolution", u"RESOLUTION") == 3);
    assert(!pn::scale_preference(key, u"OtherMobileScaleSetting"));
    assert(!pn::scale_preference(u"\\Other", u"MobileScaleSetting"));
    constexpr auto logical = u"\\REGISTRY\\MACHINE\\Software\\Microsoft\\Shell\\LogicalResolution";
    assert(pn::scale_preference(logical, u"WIDTH") == 4 && pn::scale_preference(logical, u"Height") == 5);
    assert(!pn::scale_preference(key, u"Width") && !pn::scale_preference(logical, u"MaxHeight"));
    const auto kb = pn::keyboard_asset(u"\\SYSTEMROOT\\SYSTEM32\\FINGERKBASSETS1440X2560.DLL");
    assert(kb.directory == 1 && kb.width == 1440 && kb.height == 2560);
    assert(!pn::shell_asset(u"\\SYSTEMROOT\\SYSTEM32\\FINGERKBASSETS1440X2560.DLL").directory);
    assert(!pn::keyboard_asset(u"\\SYSTEMROOT\\SYSTEM32\\SHELLCHROMEASSETS1440X2560.DLL").directory);
    assert(!pn::keyboard_asset(u"C:\\PRIVATE\\SYSTEM32\\FINGERKBASSETS1440X2560.DLL").directory);
    assert(!pn::keyboard_asset(u"\\SYSTEMROOT\\SYSTEM32\\FINGERKBASSETS0001X2560.DLL").directory);
    auto family = pn::shell_asset(u"\\??\\C:\\WINDOWS\\SYSTEM32\\SHELLCHROMEASSETS1440X2560.DLL");
    assert(family.directory == 1 && family.width == 1440 && family.height == 2560);
    assert(pn::shell_asset(u"\\SYSTEMROOT\\SYSARM32\\SHELLCHROMEASSETS1968X2184.DLL").directory == 2);
    assert(!pn::shell_asset(u"C:\\PRIVATE\\SYSTEM32\\SHELLCHROMEASSETS1440X2560.DLL").directory);
    assert(pn::shell_asset(u"\\DEVICE\\HARDDISKVOLUME3\\WINDOWS\\SYSTEM32\\SHELLCHROMEASSETS1080X2520.DLL").directory == 1);
    assert(!pn::shell_asset(u"\\DEVICE\\HARDDISKVOLUME1\\WINDOWS\\SYSTEM32\\SHELLCHROMEASSETS1080X2520.DLL").directory);
    for (auto tail : {u"01440X2560.DLL", u"1440X2560.DLL.BAK", u"1440X9999999999.DLL", u"12X456.DLL", u"1440.DLL"})
        assert(!pn::shell_asset(std::u16string(u"\\SYSTEMROOT\\SYSTEM32\\SHELLCHROMEASSETS") + tail).directory);
    assert(pn::damage_grid(1080, 2520, 0, 0, 1080, 2520) == UINT32_MAX);
    assert(pn::damage_grid(1968, 2184, 0, 1092, 1968, 2184) == 0xfffff000u);
    assert(pn::damage_grid(1440, 2560, 0, 0, 360, 2560) == 0x11111111u);
    assert(pn::damage_grid(1440, 2560, 1080, 0, 1440, 2560) == 0x88888888u);
    assert((pn::damage_grid(1440, 2560, 0, 0, 360, 2560) |
            pn::damage_grid(1440, 2560, 1080, 0, 1440, 2560)) == 0x99999999u);
    assert(!pn::damage_grid(0, 2520, 0, 0, 1080, 2520));
    assert(!pn::damage_grid(1080, 2520, 0, 200, 190, 100));
    assert(!pn::damage_grid(1080, 2520, 1080, 0, 1200, 2520));
    pn::DamageProbe damage;
    for (int i = 0; i < 4; ++i) assert(damage.observe(1080, 2520, 0x0000000fu));
    assert(!damage.observe(1080, 2520, 0x0000000fu));
    assert(damage.observe(1080, 2520, 0xffff0000u) && damage.covered == 0xffff000fu);
    assert(damage.observe(1968, 2184, 0xffu) && damage.covered == 0xffu);
    for (unsigned i = damage.samples; i < 16; ++i) assert(damage.observe(1968, 2184, std::uint32_t(1) << (i + 8)));
    assert(!damage.observe(1968, 2184, UINT32_MAX));
    damage.reset_geometry();
    assert(damage.samples == 16 && !damage.covered && !damage.observe(1080, 2520, UINT32_MAX));
    damage.reset(); assert(!damage.samples && !damage.covered && !damage.w);
    pn::CompositionProbe work;
    assert(work.snapshot()[0] == 0);
    work.record(pn::CompositionOp::Batch, true);
    work.record(pn::CompositionOp::Batch, false);
    work.record(pn::CompositionOp::Commit, true);
    work.record(pn::CompositionOp::Frame, true);
    work.record(pn::CompositionOp::Updates, false);
    const auto snapshot = work.snapshot();
    assert((snapshot == std::array<std::uint64_t, 8>{1,1,1,0,1,0,0,1}));
    pn::ProbeFrames probe;
    assert(!probe.texture(20, 20)); // no checkpoint
    assert(probe.mark() && !probe.pid && !probe.whole);
    assert(!probe.texture(0, 20) && !probe.texture(3841, 20));
    for (int i = 0; i < 16; ++i) assert(probe.texture(100, 40));
    assert(!probe.texture(100,40));
    assert(probe.damage.observe(1440, 2560, 1));
    for (int i = 0; i < 100; ++i) probe.copied(77, 1, false, 15254);
    assert(probe.mark() && !probe.whole && probe.partial == 100 && !probe.damage.samples && !probe.texture_samples);
    assert(probe.texture(100,40));
    for (int i = 0; i < 35; ++i) probe.copied(77, 1, true, 15254);
    assert(probe.mark() && probe.whole == 35 && probe.partial == 100);
    assert(probe.mark() && probe.whole == 35);  // producer withheld
    probe.copied(77, 2, false, 15254);
    assert(!probe.whole && probe.partial == 1 && probe.generation == 2);
    probe.copied(78, 2, true, 15254);
    assert(probe.whole == 1 && !probe.partial && probe.pid == 78 && probe.build == 15254);
    probe.copied(79, 2, false, 19041);
    assert(!probe.whole && probe.partial == 1 && probe.build == 19041);
    probe.copied(79, 2, true, 15254);
    assert(probe.whole == 1 && !probe.partial && probe.build == 15254);
    while (probe.mark()) {}
    assert(probe.checkpoints == 16 && !probe.mark());
    std::atomic<unsigned> budget{8}, accepted{0};
    std::vector<std::thread> workers;
    for (int i = 0; i < 16; ++i)
        workers.emplace_back([&] { if (pn::display_sample(budget)) ++accepted; });
    for (auto& worker : workers) worker.join();
    assert(accepted == 8 && budget == 0 && !pn::display_sample(budget));
}
