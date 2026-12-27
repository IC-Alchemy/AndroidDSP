# rpDSPAndroid

Android platform layer for rpDSP. This checkout follows Alembic's rpDSPx86 pin at
`b8d43f83b5cc84818ca85fa82e4a9a6f29e77a98`. Initialize it with
`git submodule update --init --recursive`.

Use JDK 17, Android SDK 36, NDK 27.1.12297006 and CMake 3.22.1.
Set `ANDROID_HOME` or use Android Studio's local SDK settings.
Run `./gradlew :android-library:assembleDebug` for arm64-v8a. Add
`-Pemulator=true` for a separate x86_64 debug build. Minimum API level is 29.
