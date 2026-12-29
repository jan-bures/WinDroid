# WinDroid compatibility roadmap

This work targets the user's own ARM64 Android device and separately authorized Windows 10 Mobile image; no Microsoft binaries, app archives, account credentials, or signing keys belong in the repository. Development and synthetic tests can run on cloud resources without using the user's devices.

## Baseline (upstream 50ff5ca)

- Native ARM64 instructions run under a userspace NT compatibility kernel; ARM32 uses translation. Graphics are mostly software-rendered; optional Vulkan Start rendering is experimental. See `KNOWN-ISSUES.md` and `docs/architecture.md`.
- Offline AppX installation through Windows File Explorer is documented; package dependencies, architecture, minimum OS version, and license requirements still affect compatibility.
- Windows 10 Mobile no longer receives security updates. Native Microsoft account login and Store downloads rely on retired services. The current guest isolation is incomplete, and its machine identity is shared across installs. Do not put personal account credentials or authentication tokens in the guest.
- Upstream documents Android 12+, 4 KiB pages and child-process constraints. A physical phone is needed before claiming speed, thermal behavior, or reliable input on that device. The cloud x86 host cannot establish native ARM64 handset performance.

## Product direction: resurrect services, preserve clients

For every retired endpoint, prefer recovering the existing Windows client with a replacement service adapter rather than rewriting the application. Treat original UI and behavior as a compatibility target. Audit the actual public protocol/configuration surface first; where a client supports configuring a standard backend, use that. Implement WinDroid-owned service contracts separately from client adapters, allowing self-hosted and supported alternatives. The adapter must be explicit, use legitimate identities and supported trust/authentication paths, and never require bypassing license, TLS or package-signature checks or capturing credentials intended for Microsoft. If no compatible integration is available, document that exact gap and use a thin host-side bridge or companion only as a last resort.

| Original experience | Replacement/bridge goal | Initial verification |
| --- | --- | --- |
| Store | Local or self-hosted catalog of licensed archive packages, metadata, dependencies and intact downloads. | HTTP catalog works; actual Store protocol and client binding are separate, unverified milestones. |
| Accounts / People | Local profiles and contacts; opt-in standards-based contact sync using supported services. | Local profile lifecycle; no guest access to personal passwords or host tokens. |
| Outlook Mail / Calendar | Prefer original clients with supported mail/calendar account configuration; otherwise bridge through an explicitly authorized backend. | Read-only synthetic account, send/sync only after distinct consent, logout/removal test. |
| OneDrive | Supported cloud storage provider or local shared-folder bridge. | User-selected test folder, read/write distinction, revocation and no background data access without consent. |
| Weather / News | Replace stale data source with a supported, licensed public weather/news API or feeds. | Compare native display against known response, attribution and offline behavior. |
| Maps | Local or licensed alternate map/geodata service, preserving the existing client where its integration is supported. | Synthetic area, offline and attribution checks; no automatic location signal or third-party access. |

## Milestones and acceptance

1. **Import and offline installation.** Provide a picker for existing local AppX/MSIX containers and bundles, keep files intact and compute a digest. Guest installation remains explicit and subject to existing package rules; no license or signature bypass. Add localized manifest presentation, architecture compatibility guidance, trusted-source provenance, and a queue for compatible packages. Start with author-distributed, open-source or user-supplied licensed packages. Test one actual app, one dependency, one incompatible architecture, a rejected package and restart persistence on an authorized ARM64 test environment. Keep unknown archives out by default.
2. **Compatibility matrix and benchmarks.** Pin the image version, device configuration and package digests. Measure cold/warm boot, app startup (ARM32 and ARM64), frame pacing, memory, CPU, sound, touch/keyboard, and clean recovery. Profile before optimizing, count actual correct outputs and compare the same workloads; do not lower diagnostic or isolation checks for speed. Add synthetic regression tests for the high-frequency paths and repeat on a physical device only with authorization.
3. **Graphics and platform bridges.** Establish software-renderer reference images and timings; compare GPU output and stability, then expand support only where parity and fallback are proven. Address camera orientation, audio first boot, resizing/display behavior, accessibility and lifecycle regressions independently.
4. **Backend and account-linked features.** Preserve original clients and supported standard account configuration when possible. Prefer separate Android-side integrations using supported, explicitly registered OAuth clients and system-browser consent, with tokens stored in the host keystore; expose only user-approved limited output (such as a downloaded document), not guest tokens. Retired proprietary endpoints cannot be assumed restorable. Do not impersonate a first-party client, fabricate device identity, disable TLS or signature checks, or claim native login works. A security review of isolation is required before considering any guest account integration. Verify any approved service with a synthetic test account, revoke access, and check logout and data cleanup.
5. **Distribution.** Use a distinct application ID, label, icon, signing key, update channel and data directory for a fork build. Keep the upstream license/required notices and existing user data intact. Build an APK without a proprietary image and document the authorized import path. No unlicensed archive redistribution, automatic system image redistribution, or production release until an actual compatible device test passes.

## Sources for later verification

- Upstream: https://github.com/WindySha/WinDroid
- Microsoft lifecycle: https://learn.microsoft.com/en-us/lifecycle/announcements/windows-10-mobile-end-of-support
- Offline package archive indexes can be used as discovery leads, but a filename and archive listing do not establish origin, rights, signature, authenticity or compatibility. Record the publisher and permitted download source for each catalog entry before offering an install.

### Current implementation checkpoint

The new Android settings importer accepts a user-chosen local package, checks basic container structure and extension, previews declared manifest identity, architecture, minimum OS targets and dependency names, enforces space and size limits, computes SHA-256, avoids replacing existing packages, and copies to Windows Downloads only after setup with Windows stopped. It does not extract executable package content, validate a publisher signature, resolve dependencies, activate licenses, or install software. MSIX and bundle container recognition does not mean the legacy OS supports every such package. Host tests use synthetic ZIP fixtures (not actual Windows packages); the Android preview has been exercised and guest installation is pending. First-frame instrumentation records preparation/kernel time only, separates initial setup, and does not claim that first frame means an interactive shell. `scripts/boot_metrics.py` summarizes a previously captured log and has synthetic parser tests. Android phase timings are available below. `services/catalog` is the first replacement backend prototype and has local loopback HTTP tests. It has not been wired to the native Store or deployed externally.

### Cloud validation boundary

The Tests workflow runs the Rust crates, Java importer, boot parser and loopback catalog tests on both x64 and [standard ARM64 Linux runners](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax). ARM jobs check the Rust host triple and JVM architecture. Page size, KVM device permissions and emulator presence on PATH are read-only observations. They cannot establish that an Android virtual device can run, that Windows starts or that the shell is responsive. See the [synthetic catalog-to-import test](../services/catalog/README.md#host-integration-check) for what can be tested without an image.

### Native client checks to run on an authorized offline guest

- **Mail launch.** [Windows documents mailto](https://learn.microsoft.com/en-us/windows/apps/develop/launch/launch-default-app#email-uri-scheme) for the default mail handler. [Browser+](../apps/browser/main.cpp) handles unsupported URI schemes through a consent prompt and Windows.System.Launcher. Its navigation handler can also cancel non-web addresses. The actual event order on this image needs testing. Open [the standalone HTML fixture](mail-handoff.html) as a local file in Browser+ inside Windows. Keep networking off. Cancel the first prompt and confirm no handoff. Retry, allow it, and record the handler, setup screen, draft recipient or error for each link. Stop at setup without signing in. Discard drafts without sending. Record the OS build and app versions. A handler launch alone establishes neither Outlook identity nor mailbox sync.
- **Mailbox setup.** [EMAIL2](https://learn.microsoft.com/en-us/windows/client-management/mdm/email2-csp) describes IMAP4 configuration, but its current edition table does not establish support on Mobile. Check the original account settings for manual Internet email setup and record incoming server, port, TLS and outgoing server options before building a bridge. Do not provision a profile from this document. A later read-only test requires a dedicated synthetic mailbox and a trusted TLS endpoint. Stop if the client requires personal credentials or an outbound send. Check removal and absence of further sync independently.
- **Store.** The documented [Store URI scheme](https://learn.microsoft.com/en-us/windows/apps/develop/launch/launch-store-app) navigates to Store pages. It supplies no documented switch for our catalog base URL. Keep the loopback adapter separate until a supported client binding can be demonstrated.

### WinDroid Lab host and original client boundaries

The fork uses a separate Android identity and manual updates. See [build and signing notes](building.md).
The optional [offline catalog](../services/catalog/README.md#offline-android-picker) checks a selected
file against user-supplied metadata. It has synthetic host and Android picker coverage. No native Store connection,
package installation, Windows session, real account access or synchronization has been demonstrated.
Read-only package review works independently of the drive. Copying still requires completed setup and shutdown.

For an isolated handler test, run `python3 services/interop/fixtures.py /tmp/new-fixtures` with a new directory.
It creates a plain synthetic .eml, a 30-minute UTC [iCalendar](https://www.rfc-editor.org/rfc/rfc5545.html)
event and a [vCard 4.0](https://www.rfc-editor.org/rfc/rfc6350.html) contact. It reads no account data,
sends nothing and does not modify the guest. On a future authorized offline guest, open copies one at
a time in File Explorer. Record the build, chosen handler, preview fields, time zone and whether cancellation
leaves data unchanged. Stop at setup or a save prompt. File associations and format support on Mobile
are unknown. A failed association does not rule out native API support.

| Experience | Documented Windows interface to test from a future guest process | What would count |
| --- | --- | --- |
| Mail | [EmailManager.ShowComposeNewEmailAsync](https://learn.microsoft.com/en-us/windows/uwp/contacts-and-calendar/sending-email) | Inspect the default compose dialog and discard without sending. |
| Calendar | [AppointmentManager.ShowAddAppointmentAsync](https://learn.microsoft.com/en-us/windows/uwp/contacts-and-calendar/managing-appointments) | Check the user-controlled preview and cancel without saving. |
| People | [ContactManager.ShowContactCard](https://learn.microsoft.com/en-us/uwp/api/Windows.ApplicationModel.Contacts.ContactManager) | Check API availability, permissions and platform support before showing a synthetic card. No address-book enumeration. |

These are UI entry points. None supplies a replacement Microsoft login or a synchronization backend.
The fixture tests check serialization only. Any future account bridge needs explicit browser consent,
host-only tokens, separately scoped access and removal tests.

### Android smoke test on Codex Cloud

At [4539e84](https://github.com/jan-bures/WinDroid/commit/4539e849124dcded991f9f4de56422b3ffe1229b)
the [PR APK](https://github.com/jan-bures/WinDroid/actions/runs/52510663783) installed and reached
the local Windows image picker screen and Settings. The Android 12 Google APIs x86_64 image (API 31,
revision 14) reported 4096-byte pages and `libndk_translation.so`. Android selected `arm64-v8a` for
the app, `/data/user/0/io.github.janbures.windroid` for private data and `io.github.janbures.windroid.files`
for the Files provider. No upstream app was installed alongside it. The disabled package and catalog
buttons on the empty drive were observed. The Windows image picker was not given any file.

Host setup used Google's Linux x86_64 emulator 37.3.10, platform tools 37.0.3 and a disposable AVD.
No KVM device was present. The emulator required its explicit unsupported TCG software mode with
`-accel off`, software graphics, no snapshots and no window. This is a functional check only.
An early install failed in StorageManagerService during initialization. Wait until
`adb shell getprop sys.boot_completed` returns 1 before installation. Android System UI briefly
reported an unresponsive process, then recovered on Wait. No native ARM64 Android performance,
Windows boot or real app compatibility follows from this test.

Tinydroid was excluded because its Android 11 runtime is below the Android 12 minimum.
The minimum SDK and native ABI requirements remain unchanged.

### Read-only mail adapter

`services/interop/mail_preview.py` accepts a dedicated, already authorized Python IMAP session and
one explicitly approved INBOX message. It uses [IMAP EXAMINE, UID FETCH and BODY.PEEK](https://www.rfc-editor.org/rfc/rfc3501.html)
to request only Subject, From and Date. A changed mailbox UIDVALIDITY, a different UID, incomplete
headers or unexpected fields stop the preview. The function never creates an account, chooses a server,
accepts login details, saves data or sends anything to the guest. The caller owns the session and must
close it after use. The 8192-byte request is a protocol limit. A production integration would also
need transport-level bounds and an independently trusted service.

Run `python3 services/interop/test_mail_preview.py` for the private socket-pair tests with a synthetic
mailbox. They verify the Python IMAP client exchange without a listening server. No live mailbox,
Outlook integration, OAuth flow or Android consent screen is implemented. The explicit opt-in argument
is a guard for a future caller, not a substitute for that consent screen.

### Single-item Calendar and People projections

The fixture command above runs two offline adapters in `services/interop/graph_preview.py`.
Both require explicit approval and the selected record ID. The caller must bind the
selection to its account and discard it on account change. The synthetic generator
approves only its own constant test data. There is no production consent UI.

| Graph v1.0 source for a future delegated caller | Minimum read scope | Fields to select |
| --- | --- | --- |
| [Get event](https://learn.microsoft.com/en-us/graph/api/event-get?view=graph-rest-1.0) | Calendars.ReadBasic | id,subject,start,end,type,isCancelled,isAllDay,recurrence |
| [Get contact](https://learn.microsoft.com/en-us/graph/api/contact-get?view=graph-rest-1.0) | Contacts.Read | id,displayName,emailAddresses |

These scopes can read more than one item. Request each separately after explaining
the scope, use the default browser and a registered application, keep tokens on the
host and recheck the selection before any handoff. Never forward a Graph response
or online ID to Windows. No sign-in or live API call runs in these tests.

- For Calendar, request UTC and compare start and end in the guest's local zone.
  Only whole-second single appointments are supported. Reject all-day, cancelled,
  recurring or ambiguous dates. A fresh local UID means repeated saves can duplicate
  an appointment. Do not auto-save. Check that no invitation, alarm or attendee appears.
- For People, compare the name and single email address in the original handler.
  Multiple addresses require a future selection step. No telephone or photo is projected.
- If a handler is missing or fields differ, record that result and cancel. Check the
  documented API in the table above separately. A preview does not establish sync.

### Installation and performance evidence

On Android 12 under x86 translation, the [b6bbbdc build](https://github.com/jan-bures/WinDroid/actions/runs/52543314322)
opened Test.tsv through Settings, listed Kit before Demo, matched Demo's digest and
displayed both architecture and minimum-build warnings. A same-size changed ZIP
produced the generic validation error. No drive was present on that test AVD.

For an authorized guest after the owner completes setup, record these outcomes separately.

1. Record OS build, package source, redistribution or private-use terms, digest, architecture
   and dependency versions. Use a publisher-signed app with an offline feature and a valid
   license. The synthetic ZIPs cannot serve as installed-app tests.
2. With Windows shut down, confirm the copy. Verify the selected file in Downloads and
   record any prerequisite files separately. This only tests staging.
3. Open the file in Windows, record the native installer's publisher, applicability and
   any error code. Stop on missing trust, license, permission or a new agreement. Use
   only the normal installer. Confirm installation independently in the apps list.
4. Offline, launch from that list, exercise the known local feature, close, shut down
   cleanly and repeat after cold start. Record the first frame and responsive Start
   separately, then check app persistence and removal. Use one session per drive.

Run the Java commands from the Tests workflow's package import step for the bounded
host profile. Two warmups precede seven measured samples with a 4 MiB payload and
250 conflicting names. Staging includes hashing and manifest inspection. Placement
includes the move within one filesystem. The probe checks the chosen path and every
byte outside the timing window. It excludes picker latency, real flash and deployment.
Timings are observations. CI gates correctness only.

The [standard ARM64 Linux run](https://github.com/jan-bures/WinDroid/actions/runs/52548375827)
provides native host coverage. It reported 4096-byte pages, no accessible KVM and no
emulator on PATH. Google lists [Linux ARM hosts as unsupported for Android Studio](https://developer.android.com/studio/install).
[Firebase Test Lab](https://firebase.google.com/docs/test-lab/usage-quotas-pricing)
lists up to five physical runs a day on Spark, subject to availability. This would
require an authorized project and uploads. No booking or transfer was made.
Only consider synthetic APK tests there after verifying Android 12+, ARM64,
4 KiB pages, data handling and available runtime. Keep private Windows files local.

For a continuous sanitized Android threadtime capture, run
`python3 scripts/boot_metrics.py path/to/log.txt`. The extra android_transitions
section uses logcat wall time for adjacent state changes within the same PID.
Exclude clock changes, mixed sessions and missing log sections. On the translated
Android 12 run at b8fddc5, COPY to Limited took 212,198 ms and Starting to UNPACK
took 108,381 ms. The intervening manual choice is excluded. Session logs state
class changes, so a work type change during unpacking may go unreported. Do not
interpret these intervals as decompressor throughput. A missing end marker yields
no sample. First-frame timings still use the app's monotonic clock.

### Measuring first unpack

Use the normal `w10m-pack unpack ... --progress --update` entry point. The Android
host already copies diagnostic lines beginning with `d ` to its private unpack.log.
The new `unpack_stage` records contain cumulative monotonic microseconds starting
inside the Rust CLI. Keep measurements from each process separate. For a fresh run,
subtract consecutive `elapsed_us` values to get intervals.

| End marker | Work since the preceding marker |
| --- | --- |
| index_ready | Open, read, verify and decode the pack index |
| files | Plan restoration, check space and inspect any existing journal |
| packages | Prepare directories, restore and verify blocks, write files and journal progress |
| finishing | Rebuild package containers and check their sizes and CRCs |
| complete | Apply metadata, finish the drive and commit the directory |

Completion means the unpacker returned success. Android overlay work and Windows
startup are separate. Interrupted, resumed and update runs may omit stages. The
progress percentage weights codecs differently and is unsuitable for estimating
remaining wall time. The CLI test uses synthetic inputs, checks the existing
five-field progress records and all 13 restored files, then checks rejection of a
changed index checksum. Run it with
`cargo test --locked --manifest-path crates/w10m-pack/Cargo.toml android_unpack_progress`.

Opening a pack reuses the verified SHA-256 to format its ID. An empty journal
skips formatting lookup keys. The image format, integrity checks, disk flushes
and recovery sequence are unchanged. The x64 synthetic measurements varied
between trials, so no end-to-end speed gain is established.

### Original account settings to check

Microsoft's [EMAIL2 reference](https://learn.microsoft.com/en-us/windows/client-management/mdm/email2-csp)
documents SERVICETYPE, INSERVER and OUTSERVER, plus separate CALENDARSERVER
and CONTACTSSERVER fields and SSL requirements. Its edition list omits Mobile.
Those fields alone establish neither a user-editable setting nor a particular
calendar or contact protocol. On an authorized guest, inspect the original
Internet email settings without entering credentials. Record which fields are
visible, whether they require an account first and whether secure transport is
available. Stop if setup requires sign-in. Do not push a provisioning profile.

For any later independent test, use a dedicated authorized synthetic service
with its own address and trusted TLS. A read-only IMAP test cannot establish SMTP
submission or People or Calendar sync. For [Exchange Online OAuth](https://learn.microsoft.com/en-us/exchange/client-developer/legacy-protocols/how-to-authenticate-an-imap-pop-smtp-application-by-using-oauth),
a configurable IMAP server alone cannot establish support for modern authorization.
Keep any future delegated access on the host. Do not point Microsoft sign-in
at another service or place an access token in a guest password field.

### First guest launch on translated Android 12

The [b8fddc5 APK](https://github.com/jan-bures/WinDroid/actions/runs/52538080343)
ran on the x86_64 software emulator described above, with 4096-byte pages and
`libndk_translation.so`. This guest attempt predates the additional Rust diagnostics.
The local image passed the source checksum check. Android's picker, copy and
unpack completed with the normal child process limits in place. From UNPACK to
the next Starting state took 4,333,972 ms, including host preparation. The overlay
reported 72 unchanged files, zero updates and zero skips.

The first launch and one normal Try again both ended with exit 139. Android
reported SIGSEGV (SI_KERNEL) in libpocketnt.so under its ARM64 translation runner,
with the same relative PC in an anonymous mapping. This does not isolate the cause.
The setup spinner belongs to Android. There were zero first-frame markers, no
Windows setup page or Start screen and no completed cold relaunch. Package
installation, offline launch and original-client behavior remain untested.
Do not use this run to estimate native speed.

A useful next comparison would require an approved isolated ARM64 Android 12+
environment with 4096-byte pages and native execution. Start with a synthetic
probe of architecture, page size, process launch and normal shutdown before
considering private image testing. [Test Lab's Arm virtual devices](https://firebase.google.com/docs/test-lab/android/avds)
have a 60-minute test limit and physical devices have a 45-minute limit.
Neither a suitable page size nor guest execution is established there.
No private image transfer, external project or device reservation is authorized
by this test plan.

### Crash comparison and recovery

The kernel Git tree at the [upstream base](https://github.com/WindySha/WinDroid/tree/50ff5caa35ca81702592876614b41fa52eac3f2b/kernel)
and b8fddc5 was identical (`f4eeff66c27156fb10eecf57083964bf604bf929`).
The kernel depends on native ARM64 register contexts and signal handling in
`kernel/src/thread.hpp` and `kernel/src/trap.cpp`. The two Android crash records
showed an x86_64 translation runner, SI_KERNEL, SIGSEGV and one anonymous
frame each at relative PC 0xa588e. There is no resolved ARM64 frame or
evidence identifying a specific source fix. An identical source tree leaves
build differences, runtime differences and an upstream defect possible.

An independent attempt with the official Android 12 default arm64-v8a r03
image passed the SDK repository checksum. Emulator 37.3.10 rejected the
arm64 AVD on this x86_64 host before Android started, including with software
TCG enabled. No private Windows data was provided to this AVD.

On any future approved native lane, first record the ABI, page size, Android
version, normal child process policy and available storage using synthetic data.
Require private storage, no shared artifacts or remote recording of the image,
and a way to shut down cleanly and retain one isolated drive across launches.
Only after separate authorization for that environment should a clean image
be tested. Earlier builds included an inherited Xbox resource edit at startup.
The fork now leaves that signed configuration alone. The earlier drive cannot
be assumed pristine. Preserve it for diagnosis only.

The local package picker now distinguishes size and SHA-256 mismatches, low
space and conflicting manifest or block map names. Choose again retains the
original catalog entry, including its size and digest. Cancelling leaves Windows
untouched. A successful preview does not verify the signature or install the app.

### Before reserving a remote device

Confirm that the provider permits general Android application testing, has
sufficient free minutes and provides an isolated session with reliable erasure.
[Samsung's published US terms](https://developer.samsung.com/terms?location=us&version=8)
restrict Remote Test Lab to applications designed solely for Samsung devices.
This fork targets Android generally. Samsung also [warns about leftover data](https://developer.samsung.com/sdp/blog/en/2022/08/23/troubleshooting-common-issues-while-using-the-remote-test-lab-service).
Do not place the private image on a shared device on the strength of a reservation.

[Android Device Streaming](https://developer.android.com/studio/run/android-device-streaming)
uses Android Studio, a Firebase project and an authenticated account with project
permissions. The [Spark allowance](https://firebase.google.com/pricing) is 30 minutes
per project per month. Check the remaining allowance before connecting. This is a
different service from Test Lab batch tests. Use Return and Erase Device at the end.
Provider erasure does not confer rights to transfer Windows or other packages.

Within an approved session, before any transfer, run
`python3 scripts/android_preflight.py --serial TARGET` with that session's
explicit ADB target. The check reads API level, primary ABI, kernel architecture,
page size and free bytes on /data. It does not enumerate targets, change settings
or upload files. Exit 2 means the readings could not be verified. Exit 1 lists
mismatches or a storage warning using the upper end of the README estimate
(5 GB before import). Exit 0 indicates a candidate only. Confirm physical device
provenance, child process behavior, application storage, rights and session limits
separately. First exercise only the Android picker and synthetic fixtures.


### Physical ARM64 validation (2026-12-29)

- Tested the `c2fac27c7cd25994df82b80c33ac799d2a389c6c` CI Lab APK on a physical ARM64 Android API 37 device with 4096-byte pages; both synthetic readiness/import instrumentation tests from the same head passed. The separately authorized local image matched the pinned upstream `v0.7.6` SHA-256. No Windows files are included here.
- First launch: image copy approximately 3 seconds, preparation 25.378 seconds, kernel to first frame 99 ms, total first-frame timing from the start of preparation 25.477 seconds. This is a single physical first-run observation, not a cold/warm performance distribution. Initial setup including built-in app installation completed after the tester accepted the license.
- Visually verified the original Windows Start tiles, all-apps list, and Photos empty collection. The original Calculator accepted normal touch input and computed `7 × 8 = 56`. No restart, independent app package installation, native Store download, real account login, content sync, or runtime download of the newly restored image downloader was tested. The latter is a separate build (`11a5fde14b5800635a6a1886df0843950be9ebda`) with successful APK and host-test CI, but not installed on the test device. No signature or security-policy changes were made to the device.
