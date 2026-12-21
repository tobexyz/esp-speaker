// esp-speaker: a speaker for Sendspin on an ESP32-S3 with a DAC.
#include <Arduino.h>
#include <ESPmDNS.h>

#include "audio_out.h"
#include "board.h"
#include "event_log.h"
#include "kit_config.h"
#include "pairing.h"  // esp-sendspin-device
#include "sendspin_server.h"
#include "state.h"
#include "web_server.h"
#include "wifi_manager.h"

namespace {

// What the speaker tells esp-device-kit: its names, and the parts of Wi-Fi that are its own (the mDNS service of the Sendspin listener and the listener).
// The namespace of the store stays "speaker", so that the stored settings, network and key survive.
const char* const kResetKeys[] = {"settings", nullptr};

void configureKit() {
    kit::Config config;
    config.productName = "ESP Speaker";
    config.defaultHostName = "esp-speaker";
    config.accessPointPrefix = "Speaker";
    config.storeNamespace = "speaker";
    config.resetKeys = kResetKeys;
    kit::Hooks hooks;
    hooks.deviceName = [] { return state::settings().deviceName; };
    hooks.webPassword = [] { return state::settings().webPassword; };
    hooks.resetSettings = [] {
        state::resetSettings();
        sendspin_device::pairing::factoryReset();  // the pairings go; the pairing key, the code and the identity stay
    };
    hooks.busy = [] { return state::link().streaming; };
    hooks.onMdnsStarted = [] {
        MDNS.addService("sendspin", "tcp", sendspin_server::kPort);
        MDNS.addServiceTxt("sendspin", "tcp", "path", sendspin_server::kPath);
        MDNS.addServiceTxt("sendspin", "tcp", "name", state::settings().deviceName.c_str());
    };
    hooks.buttonReleased = [](uint32_t heldMs) { sendspin_device::pairing::buttonReleased(heldMs); };  // BOOT held for 2 s: the pairing window
    hooks.onNetworkReady = [] { sendspin_server::start(); };
    kit::begin(config, hooks);
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println();
    Serial.println("esp-speaker " FW_VERSION " on " + String(board::current().name()));
    configureKit();  // first: the store needs its namespace
    sendspin_device::pairing::begin();
    event_log::begin();
    state::init();
    audio_out::begin();
    wifi_manager::begin();
    web_server::begin();
}

void loop() {
    wifi_manager::loop();
    web_server::loop();
    audio_out::loop();
    delay(2);
}
