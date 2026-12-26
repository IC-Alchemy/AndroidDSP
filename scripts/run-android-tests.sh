#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
abi="${1:-arm64-v8a}"
profile="${2:-}"
dir="build/test-$abi${profile:+-$profile}"
ndk="${ANDROID_HOME:?Set ANDROID_HOME}/ndk/27.1.12297006"
cmake -S . -B "$dir" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
    -DANDROID_PLATFORM=android-29 -DANDROID_ABI="$abi" -DANDROID_STL=c++_static \
    -DRPDSP_ANDROID_TESTS=ON -DRPDSP_ANDROID_RUNTIME=OFF \
    -DCMAKE_BUILD_TYPE=Release ${profile:+-DRPDSP_CPU="$profile"}
cmake --build "$dir"
remote=/data/local/tmp/rpdsp-android-$$
adb shell mkdir "$remote"
cleanup() {
    if [[ -n "${name:-}" ]]; then adb shell rm -f "$remote/$name"; fi
    adb shell rmdir "$remote"
}
trap cleanup EXIT
for test in "$dir"/external/rpdsp/*_test "$dir"/*_test; do
    name=$(basename "$test")
    adb push "$test" "$remote/$name"
    adb shell chmod 755 "$remote/$name"
    adb shell "$remote/$name"
    adb shell rm "$remote/$name"
    name=""
done
