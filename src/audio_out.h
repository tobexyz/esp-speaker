// The audio output: the I2S bus to the DAC and the task that feeds it. For now what it plays is the test tone; the Sendspin player takes this place.
#pragma once
#include <Arduino.h>

namespace audio_out {

/// Starts the I2S bus (the clocks run), then the DAC of the board. Call once from setup().
void begin();
/// Call from loop(): applies the changed settings (output, volume, mute) to the DAC.
void loop();

bool ready();           // the DAC is up
int sampleRate();
String error();         // why it is not, or empty

uint32_t blocksSent();   // blocks written to the I2S bus since the start (it must grow)
uint32_t tonesPlayed();
String diagnostics();   // registers of the DAC

/// Plays the test tone (1 kHz, 1.5 s) on the left (1), the right (2) or both (3) channels.
void playTone(int channels);

}  // namespace audio_out
