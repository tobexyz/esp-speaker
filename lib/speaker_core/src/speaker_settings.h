// The settings of the speaker that the web UI edits: validated on every change, stored as one JSON text.
#pragma once
#include <string>

#include "json.h"

namespace spk {

struct Settings {
    // the device
    std::string deviceName = "ESP Speaker";
    std::string webPassword;  // empty: the web UI is open (the user name is "admin")
    bool allowUnpaired = true;

    // the sound
    std::string output = "headphone";  // speaker, headphone, line (the board has a jack; loudspeakers have to be connected) (the line out of the 3.5 mm jack)
    int volume = 40;                 // 0 to 100
    bool muted = false;
    int outputDelayMs = 0;           // 0 to 5000: the delay of what is behind the DAC (external speakers, an amplifier)
    int gainDb = 0;                  // 0 to 9: extra analog gain of the jack (headphone and line out) on top of the volume; 0 is what the DAC starts with

    /// Applies the members that {@code patch} has; every one is validated. Nothing changes if one is wrong. The password is only changed when
    /// {@code patch} names it.
    bool apply(const sp::Json& patch, std::string* error);

    /// @param secrets whether the web password is included (the stored form: yes; the form for the web UI: no, only whether there is one)
    sp::Json toJson(bool secrets) const;

    static bool validOutput(const std::string& output);
};

}  // namespace spk
