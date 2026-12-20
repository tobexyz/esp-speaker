// The state that the tasks share: the settings.
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <string>

#include "kit_guard.h"
#include "speaker_settings.h"

namespace state {

/// A scoped lock of a FreeRTOS mutex (from esp-device-kit).
using Guard = kit::Guard;

void init();

spk::Settings settings();
/// Grows with every change: the tasks compare it with the one they applied.
uint32_t settingsVersion();
/// Validates, applies and stores the change. @return false with the reason in err
bool changeSettings(const sp::Json& patch, std::string* err);
void resetSettings();

/// What the Sendspin connection and the player say, for the web page.
struct Link {
    bool connected = false;
    std::string phase;
    std::string server;
    bool role = false;
    bool playback = false;
    bool clock = false;
    uint32_t frames = 0;
    std::string lastClose;
    bool paired = false;         // the session is keyed by a long-term PSK (the server is paired with this device)
    std::string pairingResult;   // paired, unpaired, aborted, timeout: what the server did last about pairing
    bool awaitingGesture = false;  // a server wants to pair with the static code and waits for the pairing window (hold BOOT for 2 s)
    bool codeAttempt = false;      // a pairing with the static code is running
    std::string clientId;
    // the player
    bool streaming = false;
    int rate = 0;
    uint32_t chunks = 0;
    uint32_t dropped = 0;
    uint32_t overflow = 0;
    int minBufferMs = 0;
    bool flac = false;          // the stream that runs is FLAC
    uint32_t decodeErrors = 0;
    uint32_t wireKB = 0;        // received (the payload of the chunks)
    uint32_t pcmKB = 0;         // and what it is as PCM
    // the synchronisation
    bool playing = false;
    int queuedMs = 0;
    int64_t errorUs = 0;
    uint32_t softInserted = 0;
    uint32_t softDropped = 0;
    uint32_t resyncs = 0;
    uint32_t underruns = 0;
    uint64_t lateDropped = 0;
    // the clock and the timing, to find a wrong mapping
    int64_t offsetUs = 0;      // server clock minus local clock
    int64_t aheadMs = 0;       // the last chunk's timestamp minus the server time now (should be positive: audio is sent ahead)
};
void publishLink(const Link& link);
Link link();

}  // namespace state
