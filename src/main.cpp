// esp-speaker: a speaker for Sendspin on an ESP32-S3 with a DAC.
#include <Arduino.h>

#include "audio_out.h"
#include "board.h"
#include "event_log.h"
#include "state.h"
#include "web_server.h"
#include "wifi_manager.h"

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println();
    Serial.println("esp-speaker " FW_VERSION " on " + String(board::current().name()));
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
