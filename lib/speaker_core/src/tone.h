// A test tone for the first sound: a sine on the left, the right or both channels for a time, with a short fade in and out (no click).
#pragma once
#include <cstddef>
#include <cstdint>

namespace spk {

class ToneGenerator {
public:
    enum Channels { Left = 1, Right = 2, Both = 3 };

    /// Starts a tone (a tone that is running is replaced). @param amplitude 0 to 1 of the full scale
    void start(int sampleRate, double hz, double amplitude, int channels, uint32_t durationFrames);
    void stop() { remaining_ = 0; }
    bool active() const { return remaining_ > 0; }

    /// Fills {@code frames} stereo frames (interleaved 16 bit): the tone while it runs, then silence.
    void fill(int16_t* out, size_t frames);

private:
    int sampleRate_ = 48000;
    double phase_ = 0;
    double step_ = 0;
    double amplitude_ = 0;
    int channels_ = Both;
    uint32_t total_ = 0;
    uint32_t remaining_ = 0;
    uint32_t fadeFrames_ = 0;
};

}  // namespace spk
