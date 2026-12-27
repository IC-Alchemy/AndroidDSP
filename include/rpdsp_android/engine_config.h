#pragma once

#include "midi_router.h"

#include <cstdint>

namespace rpdsp_android {

struct EngineConfig {
    int32_t channels = 2;
};

struct StreamFormat {
    int32_t sampleRate;
    int32_t channels;
    int32_t framesPerBurst;
};

struct Levels {
    float peak[2]{};
    float rms[2]{};
};

struct EngineStats {
    StreamFormat format{};
    int32_t xruns = -1;
    uint64_t blocks = 0;
    int64_t latencyUs = -1;
    MidiTransport transport = MidiTransport::None;
    uint32_t recoveries = 0;
};

}  // namespace rpdsp_android
