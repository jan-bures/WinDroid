#!/usr/bin/env bash
# Only the synthetic-readiness pair is present in this disposable public job.
set -euo pipefail
[[ ${GITHUB_ACTIONS:-} == true && ${RUNNER_OS:-} == macOS && ${RUNNER_ARCH:-} == ARM64 ]]
[[ $(uname -m) == arm64 ]]
cd "$RUNNER_TEMP/pair"
shasum -a 256 -c SHA256SUMS
export PATH="$ANDROID_HOME/platform-tools:$ANDROID_HOME/emulator:$ANDROID_HOME/cmdline-tools/latest/bin:$PATH"
# The classic launcher still requested Apple's hypervisor with -accel off.
# Use Google's separate QEMU 11 package only under existing runner licenses.
sdkmanager --channel=2 'emulators;latest' </dev/null > "$RUNNER_TEMP/sdk.log" || true
if [[ -x "$ANDROID_HOME/emulators/latest/emulator" ]]; then
    launcher="$ANDROID_HOME/emulators/latest/emulator"
    api=37.0
    graphics=(-gpu lavapipe)
else
    echo "Preview unavailable, trying classic software mode"
    launcher="$ANDROID_HOME/emulator/emulator"
    api=31
    graphics=(-gpu software -feature -HVF)
fi
echo "Testing $launcher on Android API $api"
image="system-images;android-$api;default;arm64-v8a"
sdkmanager "$image" </dev/null > "$RUNNER_TEMP/image.log" || { tail -n 4 "$RUNNER_TEMP/image.log"; exit 1; }
[[ -f "$ANDROID_HOME/system-images/android-$api/default/arm64-v8a/system.img" ]] || {
    echo "API $api Arm image unavailable with existing SDK licenses"; exit 1;
}
export ANDROID_AVD_HOME="$RUNNER_TEMP/avds"
mkdir "$ANDROID_AVD_HOME"
# Answer only avdmanager's custom hardware profile question.
echo no | avdmanager create avd --name wdprobe --package "$image"
cat >> "$ANDROID_AVD_HOME/wdprobe.avd/config.ini" <<'INI'
disk.dataPartition.size=6442450944
hw.cpu.ncore=2
hw.ramSize=2048
hw.lcd.width=480
hw.lcd.height=800
hw.lcd.density=160
hw.camera.back=none
hw.camera.front=none
INI
export ANDROID_SERIAL=emulator-5554
adb start-server
# Google's documented TCG diagnostic mode. No hypervisor or host changes.
ANDROID_I_WANT_MY_TCG=yes "$launcher" -avd wdprobe -port 5554 -accel off -no-window -no-audio \
    -no-boot-anim -show-kernel "${graphics[@]}" > "$RUNNER_TEMP/avd.log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
start=$SECONDS
while [[ $(adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r' || true) != 1 ]]; do
    if ! kill -0 "$pid" 2>/dev/null || (( SECONDS - start > 900 )); then
        grep -Ei "tcg|hvf|accelerat|error|fatal|panic|qemu version" "$RUNNER_TEMP/avd.log" | tail -n 15 || true
        tail -n 25 "$RUNNER_TEMP/avd.log"
        exit 1
    fi
    sleep 15
done
echo "Android boot observed after $((SECONDS - start)) seconds"
adb shell 'getprop ro.build.version.sdk; getprop ro.product.cpu.abi; uname -m; getconf PAGESIZE; df -k /data'
adb install app.apk
adb install -t test.apk
adb shell am instrument -w io.github.janbures.readiness.test/androidx.test.runner.AndroidJUnitRunner | tee "$RUNNER_TEMP/instrumentation.txt"
grep -F 'OK (2 tests)' "$RUNNER_TEMP/instrumentation.txt"
adb shell 'logcat -d -s WinDroidProbe:I' | tail -n 8
