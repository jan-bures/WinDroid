# The Windows image

WinDroid contains no files of Windows. The app can download the pinned, checksum-verified upstream release asset on request, or import your own authorized file. This page describes what is needed to prepare `windows.w10p` for your own use.

## What is needed

The packages of **Windows 10 Mobile, build 10.0.15254, for ARM64**: 347 cabinets (`.cab`) from which images for phones are put together,
and the feature manifests that belong to them (`DeviceImaging/*FM.xml`). Other builds do not work: the kernel and the list of what goes
into the image are made for this one.

They are Microsoft's software. This project does not provide them, and cannot tell you where to get them; do not ask for them in the
issues, and do not post links. Whether you may use them is between you and Microsoft.

The phones sold with Windows 10 Mobile had its 32-bit edition. An image or a recovery file of such a phone does not work here.

## Preparing

Unpack every cabinet into a folder of its own:

```
work/cabs/<name of the cab without .cab>/          update.mum, update.cat, *.manifest and the files
work/features/                                     the *FM.xml of DeviceImaging
```

Both places can be elsewhere; `CABS` and `FEATURES` then name them. `work/` is ignored by git, and nothing in it may be committed.

Tools: Rust, Python 3, [Zig](https://ziglang.org) 0.17.1, and LLVM with `lld` 22. On a Mac: `brew install zig llvm@22 lld@22`; elsewhere
`LLVM` and `LLD` name their `bin` folders. The profiles (`crates/w10m-image/profiles`) list the SHA-256 of every program of ours that goes
into the image; other versions of the compilers make other files, and the build then says which one differs.

## Making the pack

```
scripts/build_image.sh          # work/pack/core.w10p, about 500 MB
```

It does this:

1. **Our programs for Windows.** The graphics driver, the speaker, the camera and the 32-bit forwarders (`kernel/driver`), the apps
   and the service that registers them (`apps`) are built without a Windows SDK, against import libraries made from the packages' DLLs.
2. **The accounts.** Windows' account database can only be made by Windows' own DLLs. `crates/w10m-image/guest/provision.sh` runs them once
   on WinDroid's kernel on an Android device, and writes `crates/w10m-image/accounts.tsv`. This has to be done once; the script stops with
   the steps if the file is missing.
3. **The drive.** `w10m-image build` picks the packages of the profile, puts files, registry, rights and links in their places, and
   checks every file against the hashes in its package. `w10m-image verify` reads the result again.
4. **The pack.** `w10m-pack pack` compresses it. With `CODEC=cm` it becomes 13 % smaller, but takes minutes instead of seconds to unpack.

Two profiles: `core` is what the app uses; `full` also has the large Store apps, which do not open.

## Bringing it to the phone

- **Into the APK:** with the pack at `work/pack/core.w10p`, `./gradlew assembleRelease` puts it in ([Building](building.md)). Do not pass
  such an APK on.
- **As a file:** copy it to the phone, for example with `adb push work/pack/core.w10p /sdcard/Download/windows.w10p`, and choose it in the
  app. The app takes its own copy, and deletes it once Windows has completed its first start; the file in *Download* can go as soon as it is copied.

An update of the image replaces the files that changed. Your files, settings and apps in Windows stay.
