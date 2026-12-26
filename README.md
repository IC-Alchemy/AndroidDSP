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

## Play the sample

Run `./gradlew :sample:installDebug`, open rpDSP and press **Start**.
Use the on-screen keys to play the monophonic graph. Drag vertically on the
knob for filter cutoff. The meter shows output peak. **Stop** closes the stream.
The sample also stops when it leaves the foreground.

Use a data cable to connect a class-compliant USB controller directly to the
phone. For MIDI sent by a computer over USB, select MIDI in Android's USB
preferences and choose the phone as the computer's MIDI output. Android must
expose an output port for the sample to receive notes.

The sample queries both transports from Android 13 onward. It prefers UMP and
can fall back to the MIDI byte stream. The status distinguishes opening a port
from receiving data. USB MIDI 2 support depends on Android, the controller and
the selected USB configuration. A UMP packet can carry MIDI 1 or MIDI 2.
`getStats()[5]` reports observed input as a bit mask (1 for MIDI bytes, 2 for
UMP). Local keys have an independent parser so they preserve external running
status and do not affect this reading.

## Regression checks on Android

Run `./gradlew :android-library:testDebugUnitTest` for packet framing.
Run `./gradlew :android-library:connectedDebugAndroidTest` with one device for
stream startup, restart, keyboard input and MIDI/UMP rendering. This plays
brief notes. Set `ANDROID_SERIAL` when multiple devices are attached.

Long-press **Start** from idle for the five-minute playback check. The sample
holds a quiet note and releases it after 300 seconds. Leave keys untouched
and listen for discontinuities. Record the sample rate, frames per burst,
xruns and stream restarts. Test headphones separately by unplugging and
reconnecting them during playback. Play another note after each switch.
Verify an external controller can start and release a note and that the
status reports received input. The latency display shows Oboe's output
estimate. It excludes USB and controller transit time.

For standalone Android CMake builds, use the NDK toolchain with
`ANDROID_PLATFORM=android-29`, `ANDROID_STL=c++_shared`, and a Prefab-generated
`oboe_DIR` for the target ABI. Gradle supplies Oboe automatically.
Audio output uses one or two channels at the stream's negotiated sample rate.
Audio input and MIDI-CI are outside the current scope.
