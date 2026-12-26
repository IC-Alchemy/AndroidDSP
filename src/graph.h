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
        gain_ = 0;
        targetGain_ = 0;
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

    void onMidi(const MidiEvent& event) noexcept override {
        // Monophonic, last note wins. Ignore stale releases of earlier notes.
        if (event.status == 0x90) {
            note_ = event.data1;
            channel_ = event.channel;
            group_ = event.group;
            oscillator_.setFreq(rpdsp::midiNoteToHz(note_));
            targetGain_ = 0.16f * event.value;
        } else if ((event.status == 0x80 && event.data1 == note_ &&
                    event.channel == channel_ && event.group == group_) ||
                   (event.status == 0xb0 && (event.data1 == 120 || event.data1 == 123)) ||
                   event.status == 0xff) {
            targetGain_ = 0;
        }
    }

    void process(float* output, int32_t frames) noexcept override {
        // Oboe may vary callback sizes. Bound scratch space independently of burst size.
        constexpr int32_t capacity = 128;
        float mono[capacity];
        while (frames > 0) {
            const int32_t count = std::min(frames, capacity);
            for (int32_t i = 0; i < count; ++i) {
                gain_ += (targetGain_ - gain_) * 0.025f;
                if (gain_ < 1e-7f) gain_ = 0;
                mono[i] = filter_.process(oscillator_.process() * gain_);
            }
            writeOutput(mono, output, count, channels_);
            output += count * channels_;
            frames -= count;
        }
    }

private:
    int32_t channels_ = 2;
    float cutoff_ = 2000.0f;
    uint8_t note_ = 0;
    uint8_t channel_ = 0;
    uint8_t group_ = 0;
    float gain_ = 0;
    float targetGain_ = 0;
    rpdsp::BSplineSawOsc oscillator_;
    rpdsp::OnePoleLowpass filter_;
};

}  // namespace rpdsp_android
