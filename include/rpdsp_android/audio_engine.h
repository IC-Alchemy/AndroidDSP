#pragma once

#include "engine_config.h"

#include <cstddef>
#include <memory>

namespace rpdsp_android {

class AudioGraph {
public:
    virtual ~AudioGraph() = default;
    // Called off the audio thread on each open, including route changes.
    virtual void prepare(StreamFormat format) = 0;

    // Realtime methods. Avoid locks, allocation and calls into the VM.
    virtual void setParam(int32_t id, float value) noexcept = 0;
    virtual void onMidi(const MidiEvent&) noexcept {}
    virtual void process(float* interleavedOutput, int32_t frames) noexcept = 0;
};

class AudioEngine {
public:
    AudioEngine(EngineConfig config, std::unique_ptr<AudioGraph> graph);
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool start();
    void stop();
    bool setParam(int32_t id, float value);
    // Byte stream and local keyboard have independent running status.
    bool sendMidi(const uint8_t* bytes, std::size_t count);
    // Host-order words, including all words of each UMP packet.
    bool sendUmp(const uint32_t* words, std::size_t count);
    bool sendKeyboard(const uint8_t* bytes, std::size_t count);
    Levels getLevels() const;
    EngineStats getStats() const;

private:
    struct State;
    std::shared_ptr<State> state_;
};

}  // namespace rpdsp_android
