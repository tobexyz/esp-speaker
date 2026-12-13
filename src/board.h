// What differs between the boards: the pins of the I2S bus, the DAC behind it, how the outputs are switched and the volume is set.
// Everything else (network, web UI, Sendspin, synchronisation) is the same on every board. A new board is a new file that implements Board and a line in board::current().
#pragma once
#include <Arduino.h>
#include <stdint.h>

namespace board {

struct I2sPins {
    int bclk;
    int ws;
    int dout;
    int mclk;  // -1: not used, the DAC makes its clock from the bit clock
};

enum class Output { Speaker, Headphone, Line };

class Board {
public:
    virtual ~Board() {}
    virtual const char* name() const = 0;
    virtual I2sPins pins() const = 0;
    /// The pin of the status LED (-1: none) and of the button that is pulled low when pressed (-1: none).
    virtual int ledPin() const = 0;
    virtual int buttonPin() const = 0;

    /// Starts the DAC. The I2S clocks must be running (the DAC makes its clock from them). @return false with the reason in {@link lastError}
    virtual bool init(int sampleRate) = 0;
    virtual bool ready() const = 0;
    virtual void setOutput(Output output) = 0;
    /// @param percent 0 to 100
    virtual void setVolume(int percent) = 0;
    virtual void setMuted(bool muted) = 0;
    virtual const char* lastError() const = 0;
    /// Registers and the like for the web page, to find out why there is no sound (empty if the board has nothing to say).
    virtual String diagnostics() { return String(); }
};

/// The board this firmware is built for.
Board& current();

/// "speaker", "headphone" or "line" as the settings have it.
Output outputFromName(const char* name);

}  // namespace board
