#pragma once

#if defined(RPDSP_ANDROID_NEON)
#include <arm_neon.h>
#endif

namespace rpdsp_android {

// The example graph produces mono. Write to Oboe's interleaved float buffer.
inline void writeOutput(const float* mono, float* output, int frames, int channels) noexcept {
    int frame = 0;
#if defined(RPDSP_ANDROID_NEON)
    if (channels == 2) {
        for (; frame + 4 <= frames; frame += 4) {
            const float32x4_t samples = vld1q_f32(mono + frame);
            const float32x4x2_t stereo = {{samples, samples}};
            vst2q_f32(output + 2 * frame, stereo);
        }
    } else {
        for (; frame + 4 <= frames; frame += 4) {
            vst1q_f32(output + frame, vld1q_f32(mono + frame));
        }
    }
#endif
    for (; frame < frames; ++frame) {
        for (int ch = 0; ch < channels; ++ch) {
            output[frame * channels + ch] = mono[frame];
        }
    }
}

}  // namespace rpdsp_android
