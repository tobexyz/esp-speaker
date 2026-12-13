// The audio output: the I2S bus to the DAC and the task that feeds it with blocks of 240 frames (5 ms). The blocks come from a Source (the Sendspin player) or
// are the test tone. For every block the task says at which local time its first frame will leave the I2S bus, measured from the events of the DMA.
#pragma once
#include <Arduino.h>

namespace audio_out {

/// Where the audio comes from.
class Source {
public:
    virtual ~Source() {}
    /// Fills {@code frames} stereo frames (interleaved 16 bit). {@code localTimeOfFirstFrameMicros} is the time of esp_timer_get_time() at which the first of them
    /// leaves the I2S bus. Called from the audio task, every 5 ms: no blocking calls, no allocation.
    virtual void render(int16_t* out, size_t frames, int64_t localTimeOfFirstFrameMicros) = 0;
};

/// Starts the I2S bus (the clocks run), then the DAC of the board. Call once from setup().
void begin();
/// Call from loop(): applies the changed settings (output, volume, mute) to the DAC.
void loop();

/// The source of the audio (null: silence). Not owned.
void setSource(Source* source);
/// Switches the sample rate of the bus and the DAC (44100 or 48000). Blocks for a short time; call from the network task when a stream starts.
bool setRate(int rate);

bool ready();           // the DAC is up
int sampleRate();
String error();         // why it is not, or empty

uint32_t blocksSent();  // blocks written to the I2S bus since the start (it must grow)
uint32_t tonesPlayed();
uint32_t dmaEvents();     // buffers the DMA has sent since the bus started (one every 5 ms at 48 kHz)
int leadMs();             // how far ahead of now the last block was timed to leave the bus (about 30 ms)
int positionFrames();     // where the first block is in the stream of the DMA (about 1440 frames)
String diagnostics();   // registers of the DAC

/// Plays the test tone (1 kHz, 1.5 s) on the left (1), the right (2) or both (3) channels.
void playTone(int channels);

}  // namespace audio_out
