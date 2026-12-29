# Building

The Android app and the kernel build on macOS and Linux from this repository alone. The programs that run inside Windows and the pack
of the Windows files need the packages of Windows 10 Mobile as well: [The Windows image](windows-image.md).

## What is needed

| | |
| --- | --- |
| Android SDK | platform 36, build-tools 36, NDK 28.2.13676358 |
| JDK | 21 |
| CMake, Ninja | CMake 3.20 or later |
| Rust | 1.85 or later, with `rustup target add aarch64-linux-android` |

```
sdkmanager "platforms;android-36" "build-tools;36.0.0" "ndk;28.2.13676358"
export ANDROID_HOME=…                                  # the SDK
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/28.2.13676358
```

## The app

```
kernel/scripts/build.sh                 # the kernel, into work/build/kernel; a few minutes the first time
cd app
./gradlew assembleRelease               # app/build/outputs/apk/release/WinDroid-release.apk
adb install -r build/outputs/apk/release/WinDroid-release.apk
```

WinDroid Lab uses `io.github.janbures.windroid`. Android gives it its own private drive, preferences,
cache, task and Files authority. The Java namespace remains `run.w10m.app` for compatibility with native code.
Look for the teal launcher and the WinDroid Lab Files root. Do not share a writable drive with upstream.
The default build and CI omit Windows even if a pack exists locally. Import an authorized image through the picker.
Explicitly embedding a pack is for private testing only. Never distribute that APK.

| Property (`-P…`) | Meaning |
| --- | --- |
| `w10m.pack=FILE` | the pack to put in; empty for none |
| `w10m.kernel=DIR` | the folder with `pocketnt` and `pntgpu`, default `work/build/kernel` |
| `w10m.suffix=.dev` | another application id, to have two installed side by side |
| `w10m.build=DIR` | another folder for the output |

## Tests

```
for c in crates/*/; do cargo test --locked --manifest-path "$c/Cargo.toml"; done     # no device
kernel/tests/run.sh                                                                  # an Android device and a drive of Windows
```

`kernel/tests/run.sh` runs small Windows programs on the kernel and compares what they print with `kernel/tests/expected`. Its head and
that of `kernel/scripts/vm.sh` say how the device is prepared.

## Signing

The fork has manual updates only. Gradle uses the local debug key. PR artifacts use a fresh disposable
signing key per run, so two different runs cannot update each other in place. Uninstalling deletes the
fork’s private Windows drive. For persistent tests keep the same private fork signing key offline,
increase versionCode for upgrades and verify the certificate before installing. With `scripts/sign_apk.sh`,
set `WINDROID_KEYSTORE` to the fork keystore, `WINDROID_KEYSTORE_PASS` to its password file and
`WINDROID_LINEAGE=none`. Never use the upstream key or its rotation lineage. Keep secrets outside the repository.
The original upstream package and the Lab application are separate identities.
The APK used to boot the physical Fold was signed with a disposable key. That key is not available;
a fresh persistent Lab key cannot retroactively update that installation.

Before any persistent test update, compare the actual installed build APK and the candidate on the build host:

```sh
python3 scripts/check_apk_update.py --build-tools "$ANDROID_HOME/build-tools/36.0.0" \
  --installed /path/to/actual-installed-build.apk --candidate /path/to/reviewed-candidate.apk
```

This conservative check invokes Android's official apksigner and aapt2. It rejects invalid signatures,
different package identities or signing certificates, and non-increasing version codes. It does not
install anything, authorize installation, handle key rotation or establish upgrade or data compatibility.
Its synthetic test is `python3 scripts/check_apk_update.py --self-test`.

The persistent signing lane in `apk.yml` is a separate manually approved, non-publishing artifact operation:
use reviewed inputs from the exact build, isolated key storage, a pinned public certificate digest, a
higher versionCode and no silent fallback to a disposable key. Do not expose the persistent signing
key to pull-request code or use release tags just to obtain test builds. Before using it on a live
guest, install two successively versioned, same-signer builds on an isolated test installation and
verify the retained drive and a guest-created sentinel after restart. A backup or migration test
must precede replacing any differently signed installation; do not uninstall the existing working
Fold guest to make the installation succeed.

## GitHub Actions

| Workflow | When | What |
| --- | --- | --- |
| [`apk.yml`](../.github/workflows/apk.yml) | push to `main`, tags `v*`, pull requests, by hand | builds kernel and app **without Windows files**, checks that there are none in the APK, signs it, and keeps it with its SHA-256 as the run's artifact; a tag also makes a release |
| [`test.yml`](../.github/workflows/test.yml) | every push and pull request | unit tests of the crates, syntax of the scripts, and that neither Microsoft's files nor keys are in the tree |

Two repository secrets hold the key. Without them, as in a fork, a key made for that run signs the APK, and a tag makes no release.

```
base64 < windroid.jks | gh secret set ANDROID_KEYSTORE
gh secret set ANDROID_KEYSTORE_PASSWORD < password
```

To release a version: raise `versionCode` and `versionName` in `app/build.gradle.kts`, write it into [CHANGELOG.md](../CHANGELOG.md),
then `git tag v0.7.3 && git push origin v0.7.3`.


### Activate the persistent Lab signing lane

Only a repository administrator should perform these settings. Do not start the
persistent workflow until **all** environment protections are configured.

1. Create the GitHub Actions environment `windroid-lab-signing` with selected
   deployment branches allowing the exact `archive-import-foundation` branch
   only, no tags or PR merge refs. Require an owner review of the workflow run
   and its exact commit before the signing job can access the environment.
   Do not add these secrets at repository scope. Review any future change to
   the deployment branch or signer job before permitting it to use the key.
2. Generate a dedicated long-lived PKCS#12 Android signing key with alias
   `windroid`; securely retain a recoverable encrypted backup and its password.
   Store the base64-encoded keystore and the password as environment secrets
   `WINDROID_LAB_KEYSTORE_B64` and `WINDROID_LAB_KEYSTORE_PASSWORD`. Set the
   environment variable `WINDROID_LAB_CERT_SHA256` to the lowercase SHA-256
   digest (64 hex characters) of the public certificate. Never upload the
   keystore as an Actions artifact or commit it; never use the release key.
3. Manually run the existing APK workflow for the reviewed branch with
   `persistent_lab_signing=true` and an explicitly increasing `lab_version_code`
   greater than 16. The normal PR build does not use this key. The isolated
   signing job does not check out the repo or execute its build scripts.
   It verifies the input artifact's APK identity, version and digest, signs,
   verifies the signed certificate against the pinned fingerprint, and uploads
   only the signed APK, artifact digest and public identity metadata.
   There is no release, tag, or in-app feed mutation.
4. Produce two approved signed artifacts with successive version codes.
   Run the compatibility preflight against those two APKs, confirm the
   identical pinned signer, then test in-place upgrade on a disposable device
   install before migrating the existing Fold installation. A successful
   signature check neither establishes a safe Windows-drive migration nor
   proves native guest reflow.

GitHub environment protection and signing secret provisioning are administrative
operations, not part of PR CI. The normal build route remains disposable.
