#include "tone.h"

#include <cmath>

namespace spk {

void ToneGenerator::start(int sampleRate, double hz, double amplitude, int channels, uint32_t durationFrames) {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000;
    step_ = 2.0 * M_PI * hz / (double)sampleRate_;
    amplitude_ = amplitude < 0 ? 0 : amplitude > 1 ? 1 : amplitude;
    channels_ = channels;
    total_ = remaining_ = durationFrames;
    fadeFrames_ = (uint32_t)(sampleRate_ / 100);  // 10 ms
    if (fadeFrames_ * 2 > total_) fadeFrames_ = total_ / 2;
    phase_ = 0;
}

void ToneGenerator::fill(int16_t* out, size_t frames) {
    for (size_t i = 0; i < frames; i++) {
        int16_t l = 0, r = 0;
        if (remaining_ > 0) {
            uint32_t done = total_ - remaining_;
            double gain = 1.0;
            if (fadeFrames_ > 0) {
                if (done < fadeFrames_) gain = (double)done / (double)fadeFrames_;
                else if (remaining_ < fadeFrames_) gain = (double)remaining_ / (double)fadeFrames_;
            }
            double v = std::sin(phase_) * amplitude_ * gain * 32767.0;
            int16_t s = (int16_t)std::lround(v);
            if (channels_ & Left) l = s;
            if (channels_ & Right) r = s;
            phase_ += step_;
            if (phase_ > 2.0 * M_PI) phase_ -= 2.0 * M_PI;
            remaining_--;
        }
        out[i * 2] = l;
        out[i * 2 + 1] = r;
    }
}

}  // namespace spk
