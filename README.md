# rpDSPAndroid

Android platform layer for rpDSP. This checkout follows Alembic's rpDSPx86 pin at
`b8d43f83b5cc84818ca85fa82e4a9a6f29e77a98`. Initialize it with
`git submodule update --init --recursive`.

Use JDK 17, Android SDK 36, NDK 27.1.12297006 and CMake 3.22.1.
Set `ANDROID_HOME` or use Android Studio's local SDK settings.
Run `./gradlew :android-library:assembleDebug` for arm64-v8a. Add
`-Pemulator=true` for a separate x86_64 debug build. Minimum API level is 29.

## CPU profiles and regression checks

The NDK toolchain selects `android_arm64` for arm64-v8a. This enables NEON
for mono/stereo output. Pass `-DRPDSP_CPU=android_arm64_generic` to CMake
for the baseline ARMv8-A path. The x86_64 emulator uses `android_x86_64`.
The platform target propagates the profile to native consumers.

Run `bash scripts/run-host-tests.sh` with CMake and Ninja installed.
With one authorized arm64 device connected, run
`bash scripts/run-android-tests.sh` and
`bash scripts/run-android-tests.sh arm64-v8a android_arm64_generic`.
For an x86_64 emulator, use `bash scripts/run-android-tests.sh x86_64`.
The checks cover 31 portable headers, rpDSP's regression programs and
block output against a scalar reference, including partial SIMD vectors.
CI needs a read-only `RPDSP_READ_TOKEN` secret if the submodule is private.
