# Disposable Android readiness check

This separate app launches its own screen. It contains no Windows data, kernel,
sign-in, network client or guest boot path. The test includes only two production
classes from WinDroid, LocalCatalog and PackageImport. It creates a synthetic ZIP
in memory, rejects modified bytes, checks the matching preview and verifies cache
cleanup. It never touches a WinDroid drive.

## Run locally on an approved disposable Android target

Build from the repository root with Android SDK 36, Build Tools 36.0.0 and Java 21.

```sh
app/gradlew -p lab --no-daemon assembleDebug assembleDebugAndroidTest
```

Alternatively, extract the **synthetic-readiness** artifact from the Tests run
and use the pair from that same run. Replace TARGET with one authorized ADB serial.
Never install over an existing app or run on an unapproved target.

```sh
sha256sum -c SHA256SUMS
adb -s TARGET install app.apk
adb -s TARGET install -t test.apk
adb -s TARGET shell am instrument -w io.github.janbures.readiness.test/androidx.test.runner.AndroidJUnitRunner
```

- **deviceCandidate** launches the probe and checks Android 12+, arm64-v8a as the
  primary ABI, an aarch64 kernel, a 64-bit process, 4096-byte pages and a conservative
  5 GB free in app storage. This check should fail on a translated x86 Android
  emulator. Read the failure message or WinDroidProbe log for the measured values.
- **syntheticImport** runs independently. It can pass on an otherwise unsuitable
  device. The test uses a non-installable x64 fixture and expects the warning.

A passing result cannot establish the physical host architecture behind a VM,
guest process compatibility or Windows startup. Verify device provenance separately.
Only remove the two probe packages installed in the disposable session.

## Optional Firebase Test Lab instrumentation

There is no automatic submission. [Spark quotas](https://firebase.google.com/docs/test-lab/usage-quotas-pricing)
list up to ten virtual and five physical runs per project per day, shared across
test types. The [Android console guide](https://firebase.google.com/docs/test-lab/android/firebase-console)
explicitly requires Blaze. The [CLI guide](https://firebase.google.com/docs/test-lab/android/command-line)
requires Google authorization and a Firebase project. Its lack of an explicit
Blaze prerequisite does not guarantee Spark eligibility. Do not enable billing,
upgrade a plan or create a bucket for this test.

Only with an approved project confirmed eligible for no-billing testing, select
one current physical ARM64 device or an Arm virtual model with API 31+ from
`gcloud firebase test android models list`. Check the available project quota.
Use the two probe APKs from the same artifact, one test execution and a short
timeout. Never supply a real account to a device.

```sh
gcloud firebase test android run --project=PROJECT_ID --type=instrumentation \
  --app=app.apk --test=test.apk --device=model=MODEL,version=API \
  --timeout=5m --no-auto-google-login --no-record-video
```

[Google's run limits and cleanup](https://firebase.google.com/docs/test-lab/android/get-started)
are 45 minutes per physical test and 60 per virtual test. Devices are cleaned
or discarded between tests. [Detailed results](https://firebase.google.com/docs/test-lab/android/analyzing-results)
including logs and potentially screenshots are retained for 90 days by default.
Disabling video does not make an execution private. Do not upload images, licensed
packages, private input or credentials, or export device directories. Never assume
on-device downloading changes software rights. A Windows test requires a separate
approved environment, rights for that environment, storage and a private acquisition
and cleanup process. No such test is part of this harness.

## Optional public ARM Android experiment

Only a manual dispatch of **Tests** on the public jan-bures/WinDroid fork requests
a standard macOS Arm runner. It checks out the probe script and downloads the
synthetic pair from the same run. No Windows image, WinDroid APK or user input
belongs in this job. Runner capacity can prevent the job from starting.
An empty step list with a runner allocation error provides no device evidence.

The script uses the existing SDK licenses. It tries Google's preview emulator
with the API 37.0 Arm AOSP image. If the preview emulator is unavailable it
tries the classic API 31 configuration with hardware acceleration explicitly
off. It stops if its chosen image is unavailable. It uses Google's [software emulation diagnostic
mode](https://developer.android.com/studio/run/emulator-commandline) with a
15-minute Android startup budget. Google labels this mode unsupported.
A successful run should show the Android boot time, guest characteristics
and both instrumentation tests passing. Timings include software emulation
and polling delay. They cannot predict phone performance.
