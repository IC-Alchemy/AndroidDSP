# rpDSPAndroid — Plan

**Decision (Nate, Dec 26, 2026):** Separate repo, parallel to rpDSPx86. Not an Android target inside core rpDSP.
**Purpose:** A reusable Android platform build + runtime for rpDSP, so future apps — synths, a midi2audio app, effects — all sit on the same layer instead of each re-solving Android audio/MIDI.
**Status:** Plan only. No repo created, nothing built, until Nate says go.

---

## 1. Naming and mirroring rpDSPx86

Proposed repo: `IC-Alchemy/rpDSPAndroid`

Mirror the conventions Alembic already uses for rpDSPx86, so a developer who knows one knows the other:

| rpDSPx86 (Windows) | rpDSPAndroid (proposed) |
|---|---|
| Pinned submodule at `external/rpdsp` | Same: pinned submodule at `external/rpdsp`, same pin discipline |
| Folder / CMake target / namespace keep the short `rpdsp` name in the consuming app | Same inside consuming apps; the platform target is `rpdsp_android` |
| `RPDSP_CPU` profile applies to the whole build, configure prints the profile it chose | Same variable, new values (see §3), configure prints `rpDSPAndroid: RPDSP_CPU profile ...` |
| Zen 3 / generic x86 profiles, tuned binaries may not run on other CPUs | `android_arm64` / `android_arm64_generic` profiles, no x86 intrinsics in ARM builds |
| 31 of 35 headers in use, 4 Pico-hardware headers excluded | Same 31 headers, same 4 excluded |

Rule: core rpDSP stays untouched. No Android, JNI, Oboe, or Gradle code ever lands in the core repo. All Android mess lives in this repo.

## 2. Repo layout

```text
rpDSPAndroid/
  README.md
  CHANGELOG.md
  CMakeLists.txt              # top-level native build, usable without Gradle
  external/
    rpdsp/                    # pinned submodule -> core rpDSP
  include/rpdsp_android/
    audio_engine.h            # Oboe engine interface, no JNI types
    midi_router.h             # MIDI 1 bytes + UMP -> rpDSP events
    param_queue.h             # lock-free SPSC param / event queues
    engine_config.h           # sample rate, channels, frames-per-burst
  src/
    audio_engine_oboe.cpp
    midi_router.cpp
    ump_convert.cpp           # UMP <-> internal event normalization
    jni_bridge.cpp            # the ONLY file that knows JNI
  android-library/
    build.gradle.kts          # Android Library module -> AAR + Prefab publishing
    src/main/cpp/CMakeLists.txt
  sample/
    # Minimal template app: one rpDSP graph, on-screen keyboard, nothing else
  tests/
    host/                     # scalar vs NEON numeric equivalence, queue tests
    device/                   # on-device smoke: stream opens, no underruns at target burst
  scripts/
    build-aar.sh
    run-host-tests.sh
  .github/workflows/
    build.yml                 # arm64-v8a + x86_64 (emulator) build, host tests
```

Consuming app usage, target state:

```cmake
add_subdirectory(external/rpdsp-android)
target_link_libraries(my_synth PRIVATE rpdsp_android)
```

or via the AAR/Prefab package from the Android Library module, so Kotlin apps can add it as a Gradle dependency and still link the native target by name.

## 3. Layer 1 — CPU profile (core port)

New `RPDSP_CPU` values:

- `android_arm64` — `-march=armv8-a+simd`, NEON intrinsics paths where x86 has SSE/AVX, for current phones
- `android_arm64_generic` — no tuning beyond armv8-a baseline, safe fallback build
- `android_x86_64` — emulator/CI only, reuses generic x86 paths, never shipped

ABIs shipped: `arm64-v8a` only. `x86_64` built in CI for emulator tests only.

Acceptance criteria:
- [ ] All in-use rpDSP headers compile for arm64-v8a with the NDK clang, no warnings-as-errors failures
- [ ] Existing rpDSP test suite passes cross-compiled / on emulator
- [ ] NEON vs scalar output matches within rpDSP's existing test tolerances, block-for-block, on a fixed test signal set
- [ ] Configure step prints the chosen profile, like rpDSPx86 does

## 4. Layer 2 — Platform runtime (the reusable part)

### 4.1 Oboe audio engine
- Oboe stream: `PerformanceMode::LowLatency`, `SharingMode::Exclusive`, `AudioFormat::Float`, stereo out (mono/stereo configurable in `EngineConfig`)
- No hardcoded sample rate: open at device native rate (usually 48000), read it back, init rpDSP graphs with that rate
- `onAudioReady()`: drain MIDI/param queues, call graph `process()`, write out. No allocation, no locks, no JNI, no logging in the callback
- `onErrorAfterClose()`: full stream teardown and rebuild — headphone unplug, route change, Bluetooth connect/disconnect
- Input stream is optional and off by default; effects apps opt in, which is when `RECORD_AUDIO` and Android acoustic echo/noise suppression become that app's problem, not the library's default

### 4.2 MIDI — built for a future midi2audio app
- Accepts two transports and normalizes both to one internal rpDSP event type:
  1. MIDI 1.0 byte streams — from NDK `AMidi` (API 29+) or forwarded from Kotlin `android.media.midi`
  2. UMP `uint32_t` packets — MIDI 2.0 where the device/USB stack actually delivers it
- Conversion lives in `midi_router` / `ump_convert`, unit-tested on host, so apps never write their own UMP parsing
- Events are timestamped to the next audio block and delivered via the lock-free queue; the MIDI thread never calls into a graph directly
- Honest limit, documented in README: Android USB MIDI 2.0 / UMP delivery is device-dependent. The library detects and reports what the device actually gave it, it does not promise UMP where Android only delivers MIDI 1

### 4.3 JNI surface — small, stable, versioned
Every consuming app uses exactly this, no app writes its own JNI:

```text
createEngine(config) / destroyEngine(handle)
start(handle) / stop(handle)
setParam(handle, paramId, value)
sendMidi(handle, bytes) / sendUmp(handle, words)
getLevels(handle) -> peak / rms per channel (for meters)
```

Param IDs are per-graph enums owned by the app; the library treats them as opaque ints.

### 4.4 Build / Play requirements baked in from the start
- NDK CMake build, 16 KB page-size linker alignment (`-Wl,-z,max-page-size=16384`) — the audit Swarmory already had to pass
- `minSdk 29` for the library (gets `AMidi` and modern AAudio behavior), consuming apps may set their own higher floor
- No dynamic code loading, no writable+executable memory, nothing that would trip Play policy for native libraries

## 5. Layer 3 — Sample template app

One app, deliberately throwaway UI:
- One rpDSP oscillator + filter graph from the in-use headers
- On-screen keyboard + external USB MIDI in, both routed through `midi_router`
- Start/stop, one cutoff knob (`setParam`), one level meter (`getLevels`)

Acceptance criteria — and this is the gate for calling v1 done:
- [ ] Runs on Nate's physical phone, not just emulator
- [ ] No audible glitches at the device's native burst size over a 5-minute run
- [ ] Headphone unplug/replug recovers audio without an app restart
- [ ] External MIDI note in -> sound out, latency is the Oboe stream's reported latency, no extra queue hop

## 6. Phases

1. **Phase 0 — Scaffold:** repo, submodule pin matching Alembic's current rpDSP pin, empty CMake/Gradle wiring builds a hello-world .so for arm64-v8a. No DSP yet.
2. **Phase 1 — CPU profile:** §3 complete, host tests green.
3. **Phase 2 — Audio only:** Oboe engine + JNI, sample app plays a fixed rpDSP tone, knob changes a param. No MIDI yet.
4. **Phase 3 — MIDI:** `midi_router` for MIDI 1, on-screen keyboard + USB MIDI working in sample.
5. **Phase 4 — UMP:** UMP input path + conversion tests, device capability reporting.
6. **Phase 5 — Packaging:** AAR/Prefab publishing, README with a worked consuming-app example, version tag `v0.1.0`. Only after the on-phone gate in §5 passes.

Each phase is one PR, merged only on Nate's say-so, per his standing rule.

## 7. Explicitly out of scope for v1

- Any real synth UI, patch management, or preset system — those belong to the first consuming app, not the library
- Audio input / effects processing (designed for in §4.1, not built)
- MIDI-CI / property exchange — revisit when a consuming app needs it, same as Alembic's staged approach
- iOS / desktop — this repo is Android-only by design; desktop stays rpDSPx86 / core

## 8. Open questions for Nate

1. Repo name: `rpDSPAndroid` as proposed, or match the x86 style more literally?
2. Submodule pin: start from the exact pin Alembic uses today, so Android and Windows are provably on the same core?
3. minSdk 29 floor for the library — acceptable, or do you need older devices for any planned hardware companion?
