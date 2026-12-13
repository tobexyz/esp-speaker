// What the device keeps in its flash (NVS): the settings, the Wi-Fi network, the key of the device.
#pragma once
#include <Arduino.h>

#include <string>

#include "speaker_settings.h"

namespace store {

/// Loads the settings; the defaults for what is not stored (or damaged).
void loadSettings(spk::Settings& out);
void saveSettings(const spk::Settings& settings);

struct Wifi {
    String ssid;
    String password;
};
Wifi loadWifi();
void saveWifi(const String& ssid, const String& password);

/// The static key of the device (its identity for the protocol): made from the hardware random number generator on the first start.
void loadIdentity(uint8_t privateKey[32], uint8_t publicKey[32]);

/// Erases the settings and the Wi-Fi network (the identity stays: it is not a setting).
void factoryReset();

}  // namespace store
