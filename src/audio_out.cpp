#include "audio_out.h"

#include <driver/i2s_std.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>

#include "board.h"
#include "state.h"
#include "tone.h"

namespace audio_out {

namespace {

const int kRate = 48000;
const int kBlockFrames = 240;  // 5 ms

i2s_chan_handle_t gTx = nullptr;
std::atomic<int> gToneRequest{0};
std::atomic<uint32_t> gBlocks{0};
std::atomic<uint32_t> gTones{0};
uint32_t gAppliedVersion = 0;
bool gStarted = false;
String gError;

void task(void*) {
    spk::ToneGenerator tone;
    int16_t block[kBlockFrames * 2];
    for (;;) {
        int request = gToneRequest.exchange(0);
        if (request != 0) {
            tone.start(kRate, 1000.0, 0.5, request, kRate * 3 / 2);
            gTones++;
        }
        tone.fill(block, kBlockFrames);
        size_t written = 0;
        if (i2s_channel_write(gTx, block, sizeof(block), &written, portMAX_DELAY) == ESP_OK) gBlocks++;
    }
}

bool startI2s() {
    board::I2sPins pins = board::current().pins();
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan.dma_desc_num = 6;
    chan.dma_frame_num = kBlockFrames;
    chan.auto_clear = true;  // silence, not the last block over and over, if the task is late
    if (i2s_new_channel(&chan, &gTx, nullptr) != ESP_OK) return false;
    i2s_std_config_t cfg = {};
    cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(kRate);
    cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    cfg.gpio_cfg.mclk = pins.mclk >= 0 ? (gpio_num_t)pins.mclk : I2S_GPIO_UNUSED;
    cfg.gpio_cfg.bclk = (gpio_num_t)pins.bclk;
    cfg.gpio_cfg.ws = (gpio_num_t)pins.ws;
    cfg.gpio_cfg.dout = (gpio_num_t)pins.dout;
    cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
    if (i2s_channel_init_std_mode(gTx, &cfg) != ESP_OK) return false;
    return i2s_channel_enable(gTx) == ESP_OK;
}

void applySettings() {
    spk::Settings s = state::settings();
    board::Board& b = board::current();
    b.setOutput(board::outputFromName(s.output.c_str()));
    b.setVolume(s.volume);
    b.setMuted(s.muted);
}

}  // namespace

void begin() {
    if (!startI2s()) {
        gError = "the I2S bus did not start";
        return;
    }
    delay(50);  // the DAC makes its clock from the bit clock: let it run
    board::Board& b = board::current();
    if (!b.init(kRate)) {
        gError = b.lastError();
        Serial.printf("DAC: %s\n", gError.c_str());
    } else {
        applySettings();
        gAppliedVersion = state::settingsVersion();
    }
    xTaskCreatePinnedToCore(task, "audio", 4096, nullptr, 10, nullptr, 1);
    gStarted = true;
}

void loop() {
    if (!gStarted || !board::current().ready()) return;
    uint32_t v = state::settingsVersion();
    if (v != gAppliedVersion) {
        gAppliedVersion = v;
        applySettings();
    }
}

bool ready() { return gStarted && board::current().ready(); }
int sampleRate() { return kRate; }
String error() { return gError; }

uint32_t blocksSent() { return gBlocks; }
uint32_t tonesPlayed() { return gTones; }
String diagnostics() { return board::current().diagnostics(); }

void playTone(int channels) {
    if (channels >= 1 && channels <= 3) gToneRequest = channels;
}

}  // namespace audio_out
