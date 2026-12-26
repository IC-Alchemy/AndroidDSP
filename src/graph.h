#pragma once

#include <rpdsp/filter.h>
#include <rpdsp/oscillator.h>
#include <rpdsp_android/audio_engine.h>
#include <rpdsp_android/output.h>

#include <algorithm>

namespace rpdsp_android {

class ExampleGraph final : public AudioGraph {
public:
    void prepare(StreamFormat format) override {
        channels_ = format.channels;
        oscillator_.prepare(format.sampleRate);
        oscillator_.setFreq(440.0f);
        oscillator_.reset();
        filter_.prepare(format.sampleRate);
        filter_.setCutoff(cutoff_);
        filter_.reset();
    }

    void setParam(int32_t id, float value) noexcept override {
        if (id == 0) {
            cutoff_ = std::clamp(value, 80.0f, 14000.0f);
            filter_.setCutoff(cutoff_);
        }
    }

    void process(float* output, int32_t frames) noexcept override {
        // Oboe may vary callback sizes. Bound scratch space independently of burst size.
        constexpr int32_t capacity = 128;
        float mono[capacity];
        while (frames > 0) {
            const int32_t count = std::min(frames, capacity);
            for (int32_t i = 0; i < count; ++i) {
                mono[i] = filter_.process(oscillator_.process() * 0.12f);
            }
            writeOutput(mono, output, count, channels_);
            output += count * channels_;
            frames -= count;
        }
    }

private:
    int32_t channels_ = 2;
    float cutoff_ = 2000.0f;
    rpdsp::BSplineSawOsc oscillator_;
    rpdsp::OnePoleLowpass filter_;
};

}  // namespace rpdsp_android
