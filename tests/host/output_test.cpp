#include <rpdsp/oscillator.h>
#include <rpdsp/filter.h>
#include <rpdsp_android/output.h>

#include <array>
#include <cstdio>

int main() {
    rpdsp::BSplineSawOsc oscillator;
    rpdsp::OnePoleLowpass filter;
    oscillator.prepare(48000);
    oscillator.setFreq(433.0f);
    filter.prepare(48000);
    filter.setCutoff(2500.0f);
    std::array<float, 257> signal{};
    std::array<float, 515> output{};
    for (int frames : {0, 1, 3, 4, 5, 16, 31, 64, 96, 192, 257}) {
        for (int i = 0; i < frames; ++i) {
            signal[i] = filter.process(oscillator.process());
        }
        for (int channels : {1, 2}) {
            output.fill(42.0f);
            rpdsp_android::writeOutput(signal.data(), output.data(), frames, channels);
            for (int i = 0; i < frames * channels; ++i) {
                if (output[i] != signal[i / channels]) {
                    std::fprintf(stderr, "Mismatch at frame %d of %d\n", i / channels, frames);
                    return 1;
                }
            }
            if (output[frames * channels] != 42.0f) return 1;
        }
    }
}
