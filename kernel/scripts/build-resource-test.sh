#!/usr/bin/env bash
# Build the standalone ARM64 resource experiment outside the APK staging tree.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
: "${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to the project NDK}"
out="${1:?Supply a separate build directory}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
cargo build --locked --release --manifest-path "$root/tests/resource-digest/Cargo.toml" \
  --target aarch64-linux-android --target-dir "$out/digest"
cmake -S "$root" -B "$out" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-31 -DCMAKE_BUILD_TYPE=Release \
  -DPOCKETNT_TEST_RESOURCES=ON
cmake --build "$out" --target pocketnt -j "${JOBS:-4}"
test -x "$out/pocketnt-resources"
