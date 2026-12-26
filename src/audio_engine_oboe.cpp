#include <rpdsp_android/audio_engine.h>
#include <rpdsp_android/param_queue.h>

#include <oboe/Oboe.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <utility>

namespace rpdsp_android {

struct AudioEngine::State final : oboe::AudioStreamDataCallback,
                                  oboe::AudioStreamErrorCallback,
                                  std::enable_shared_from_this<State> {
    State(EngineConfig config, std::unique_ptr<AudioGraph> graph)
        : config(config), graph(std::move(graph)) {}

    // Control operations and Oboe's error thread serialize stream ownership.
    // The audio callback only touches graph state, SPSC queues and atomics.
    std::mutex control;
    EngineConfig config;
    std::unique_ptr<AudioGraph> graph;
    std::shared_ptr<oboe::AudioStream> stream;
    StreamFormat format{};
    uint32_t recoveries = 0;

    struct Param {
        int32_t id;
        float value;
    };
    ParamQueue<Param, 128> params;
    std::atomic<uint64_t> blocks{0};
    std::atomic<float> peak[2]{};
    std::atomic<float> rms[2]{};
    static_assert(std::atomic<float>::is_always_lock_free);
    static_assert(std::atomic<uint64_t>::is_always_lock_free);

    bool open() {
        if (!graph || (config.channels != 1 && config.channels != 2)) return false;
        oboe::AudioStreamBuilder builder;
        builder.setDirection(oboe::Direction::Output)
            ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
            ->setSharingMode(oboe::SharingMode::Exclusive)
            ->setFormat(oboe::AudioFormat::Float)
            ->setChannelCount(config.channels)
            ->setDataCallback(shared_from_this())
            ->setErrorCallback(shared_from_this());
        if (builder.openStream(stream) != oboe::Result::OK) return false;

        format = {stream->getSampleRate(), stream->getChannelCount(), stream->getFramesPerBurst()};
        if (format.channels != config.channels || stream->getFormat() != oboe::AudioFormat::Float) {
            close();
            return false;
        }
        stream->setBufferSizeInFrames(2 * format.framesPerBurst);
        graph->prepare(format);
        if (stream->start() == oboe::Result::OK) return true;
        close();
        return false;
    }

    void close() {
        if (!stream) return;
        stream->stop();
        stream->close();
        stream.reset();
        for (int ch = 0; ch < 2; ++ch) {
            peak[ch].store(0, std::memory_order_relaxed);
            rms[ch].store(0, std::memory_order_relaxed);
        }
    }

    bool onError(oboe::AudioStream* failed, oboe::Result) override {
        // Take ownership of stop/close here so queries never race Oboe's close.
        // A late error from an already stopped stream must not restart playback.
        std::lock_guard lock(control);
        if (stream.get() == failed) {
            close();
            if (open()) ++recoveries;
        }
        return true;
    }

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* data, int32_t frames) override {
        Param param;
        for (auto count = params.size(); count > 0 && params.pop(param); --count) {
            graph->setParam(param.id, param.value);
        }

        auto* output = static_cast<float*>(data);
        graph->process(output, frames);
        for (int ch = 0; ch < format.channels; ++ch) {
            float maximum = 0;
            float sum = 0;
            for (int32_t i = 0; i < frames; ++i) {
                const float sample = output[i * format.channels + ch];
                maximum = std::max(maximum, std::abs(sample));
                sum += sample * sample;
            }
            peak[ch].store(maximum, std::memory_order_relaxed);
            rms[ch].store(std::sqrt(sum / frames), std::memory_order_relaxed);
        }
        blocks.fetch_add(1, std::memory_order_relaxed);
        return oboe::DataCallbackResult::Continue;
    }
};

AudioEngine::AudioEngine(EngineConfig config, std::unique_ptr<AudioGraph> graph)
    : state_(std::make_shared<State>(config, std::move(graph))) {}

AudioEngine::~AudioEngine() {
    stop();
}

bool AudioEngine::start() {
    std::lock_guard lock(state_->control);
    if (state_->stream) return true;
    state_->blocks.store(0, std::memory_order_relaxed);
    state_->recoveries = 0;
    return state_->open();
}

void AudioEngine::stop() {
    std::lock_guard lock(state_->control);
    state_->close();
    state_->params.clear();
}

bool AudioEngine::setParam(int32_t id, float value) {
    std::lock_guard lock(state_->control);
    return std::isfinite(value) && state_->params.push({id, value});
}

Levels AudioEngine::getLevels() const {
    Levels levels;
    for (int ch = 0; ch < 2; ++ch) {
        levels.peak[ch] = state_->peak[ch].load(std::memory_order_relaxed);
        levels.rms[ch] = state_->rms[ch].load(std::memory_order_relaxed);
    }
    return levels;
}

EngineStats AudioEngine::getStats() const {
    std::lock_guard lock(state_->control);
    EngineStats stats;
    stats.blocks = state_->blocks.load(std::memory_order_relaxed);
    stats.recoveries = state_->recoveries;
    if (state_->stream) {
        stats.format = state_->format;
        const auto xruns = state_->stream->getXRunCount();
        if (xruns) stats.xruns = xruns.value();
        const auto latency = state_->stream->calculateLatencyMillis();
        if (latency) stats.latencyUs = std::llround(latency.value() * 1000);
    }
    return stats;
}

}  // namespace rpdsp_android
