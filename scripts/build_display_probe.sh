#!/usr/bin/env bash
# Disposable PR build. Never use the Lab or release signing environment.
set -euo pipefail
[[ "$GITHUB_EVENT_NAME" == pull_request && "$GITHUB_REPOSITORY" == jan-bures/WinDroid && "$GITHUB_HEAD_REF" == archive-import-foundation ]]
umask 077
bt="$ANDROID_HOME/build-tools/36.0.0"
app/gradlew -p app --no-daemon assembleRelease -Pw10m.pack= -Pw10m.displayProbe=true -Pw10m.build=work/display-probe
inputs=(work/display-probe/outputs/apk/release/*-release.apk)
[[ ${#inputs[@]} == 1 && -f "${inputs[0]}" ]]
keys=$(mktemp -d "$RUNNER_TEMP/display-probe.XXXXXXXX")
export WINDROID_KEYSTORE="$keys/probe.jks" WINDROID_KEYSTORE_PASS="$keys/password" WINDROID_LINEAGE=none
openssl rand -hex 24 > "$keys/password"
keytool -genkeypair -alias windroid -keystore "$WINDROID_KEYSTORE" -storepass:file "$keys/password" \
  -keyalg RSA -keysize 2048 -validity 365 -dname "CN=Disposable Scale Trial"
mkdir probe-out
apk=probe-out/WinDroid-Scale-Trial.apk
scripts/sign_apk.sh "${inputs[0]}" "$apk"
"$bt/apksigner" verify --min-sdk-version 31 --print-certs "$apk" > probe-out/certificate.txt
grep -F 'Signer #1 certificate DN: CN=Disposable Scale Trial' probe-out/certificate.txt
"$bt/aapt2" dump badging "$apk" > "$keys/badging"
grep -F "package: name='io.github.janbures.scaletrial'" "$keys/badging"
grep -F "application-label:'WinDroid Scale Trial'" "$keys/badging"
grep -F 'certificate SHA-256 digest:' probe-out/certificate.txt
stat -c 'APK bytes %s' "$apk"
grep -F "native-code: 'arm64-v8a'" "$keys/badging"
"$bt/aapt2" dump xmltree "$apk" --file AndroidManifest.xml > "$keys/manifest"
# Release resource shrinking may shorten XML paths. Find the compiled static shortcut.
shortcut=$(python3 - "$apk" <<'PYTHON'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as z:
    matches = []
    for name in z.namelist():
        if name.startswith("res/") and name.endswith(".xml"):
            xml = z.read(name)
            if any("targetPackage".encode(enc) in xml for enc in ("utf8", "utf-16le")):
                matches.append(name)
    assert len(matches) == 1, matches
    print(matches[0])
PYTHON
)
"$bt/aapt2" dump xmltree "$apk" --file "$shortcut" > "$keys/shortcut"
grep -F 'io.github.janbures.scaletrial' "$keys/shortcut"
grep -F 'io.github.janbures.scaletrial.settings' "$keys/manifest"
unzip -Z1 "$apk" > "$keys/entries"
if grep -E 'io\.github\.janbures\.scaleprobe|io\.github\.janbures\.displayprobe|io\.github\.janbures\.windroid|SharedFiles|REQUEST_INSTALL_PACKAGES|sharedUserId' "$keys/manifest" "$keys/shortcut" ||
   grep -iE '\.w10p$' "$keys/entries"; then exit 1; fi
(cd probe-out && sha256sum *.apk > SHA256SUMS && cat SHA256SUMS)
printf 'PR head %s\nMerge %s\nRun %s attempt %s\n' "$PR_HEAD_SHA" "$GITHUB_SHA" "$GITHUB_RUN_ID" "$GITHUB_RUN_ATTEMPT" > probe-out/source.txt
