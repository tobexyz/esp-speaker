#include "audio_out.h"

#include <driver/i2s_std.h>
#include <esp_attr.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>

#include "board.h"
#include "state.h"
#include "tone.h"

namespace audio_out {

namespace {

const int kBlockFrames = 240;  // 5 ms at 48 kHz; also the size of one DMA buffer, so that one event of the DMA is one block
const int kDmaBuffers = 6;
const int kWindow = 24;        // blocks over which the position of the first block in the DMA stream is estimated

i2s_chan_handle_t gTx = nullptr;
SemaphoreHandle_t gIo = nullptr;   // held by the audio task for one block, and by a change of the rate
SemaphoreHandle_t gDac = nullptr;  // everything that talks to the DAC over I2C
std::atomic<int> gRate{48000};
std::atomic<uint32_t> gEpoch{0};  // grows with every restart of the bus: the timeline starts again
std::atomic<int> gToneRequest{0};
std::atomic<uint32_t> gBlocks{0};
std::atomic<uint32_t> gTones{0};
std::atomic<int> gLeadMs{0};
std::atomic<int> gPosition{0};
std::atomic<Source*> gSource{nullptr};
uint32_t gAppliedVersion = 0;
bool gStarted = false;
String gError;

// what the event of the DMA tells: the number of buffers that were sent since the clocks started, and when the last one was
portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;
uint32_t gSent = 0;
int64_t gSentAt = 0;

// in IRAM: the driver refuses a callback in flash when its interrupt is IRAM safe
bool IRAM_ATTR onSent(i2s_chan_handle_t, i2s_event_data_t*, void*) {
    int64_t now = esp_timer_get_time();
    portENTER_CRITICAL_ISR(&gMux);
    gSent++;
    gSentAt = now;
    portEXIT_CRITICAL_ISR(&gMux);
    return false;
}

class Lock {
public:
    explicit Lock(SemaphoreHandle_t m) : m_(m) { xSemaphoreTake(m_, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(m_); }

private:
    SemaphoreHandle_t m_;
};

// Where the stream of blocks is in the stream of the DMA, and when a frame of it leaves the bus.
// The DMA sends buffers of 240 frames one after the other (zeros when there is nothing). The first write of the task waits for a buffer that was sent, and every
// further write for the next one that is sent, so that a block that was just written leaves after the 5 buffers that are queued before it: its first frame is the
// frame (sent + 5) * 240 of the DMA stream, "sent" counted when the write returned. A task that comes late sees a larger count, never a smaller one, so the smallest
// estimate of the last blocks is the true position. The event of a buffer is the time at which its last frame has left the DMA.
struct Timeline {
    bool haveBase = false;
    double base = 0;        // the local time at which frame 0 of the DMA stream left, microseconds (smoothed)
    uint64_t written = 0;   // frames of the stream of blocks written since the start of the DMA
    int64_t window[kWindow];
    int count = 0;
    int next = 0;

    void reset() {
        haveBase = false;
        written = 0;
        count = 0;
        next = 0;
    }
    int64_t position() const {  // frames in the DMA stream before the first block
        if (count == 0) return (int64_t)kDmaBuffers * kBlockFrames;
        int64_t m = window[0];
        for (int i = 1; i < count; i++) m = window[i] < m ? window[i] : m;
        return m;
    }
};

void task(void*) {
    spk::ToneGenerator tone;
    int16_t block[kBlockFrames * 2];
    Timeline tl;
    uint32_t epoch = 0;
    for (;;) {
        int request = gToneRequest.exchange(0);
        Lock io(gIo);
        int rate = gRate;
        if (request != 0) tone.start(rate, 1000.0, 0.5, request, (uint32_t)rate * 3 / 2);

        uint32_t sent;
        int64_t sentAt;
        portENTER_CRITICAL(&gMux);
        sent = gSent;
        sentAt = gSentAt;
        portEXIT_CRITICAL(&gMux);
        if (epoch != gEpoch) {  // the bus was restarted
            epoch = gEpoch;
            tl.reset();
        }
        if (sent > 0) {
            double base = (double)sentAt - (double)sent * kBlockFrames * 1e6 / rate;
            tl.base = tl.haveBase ? tl.base + (base - tl.base) / 16.0 : base;
            tl.haveBase = true;
        }
        int64_t localFirst = tl.haveBase ? (int64_t)(tl.base + (double)(tl.position() + (int64_t)tl.written) * 1e6 / rate) : esp_timer_get_time() + 30000;

        gLeadMs = (int)((localFirst - esp_timer_get_time()) / 1000);
        gPosition = (int)tl.position();
        Source* src = gSource.load();
        if (tone.active()) {
            tone.fill(block, kBlockFrames);
        } else if (src != nullptr) {
            src->render(block, kBlockFrames, localFirst);
        } else {
            memset(block, 0, sizeof(block));
        }

        size_t written = 0;
        if (i2s_channel_write(gTx, block, sizeof(block), &written, portMAX_DELAY) == ESP_OK) {
            gBlocks++;
            portENTER_CRITICAL(&gMux);
            uint32_t after = gSent;
            portEXIT_CRITICAL(&gMux);
            tl.window[tl.next] = (int64_t)(after + kDmaBuffers - 1) * kBlockFrames - (int64_t)tl.written;
            tl.next = (tl.next + 1) % kWindow;
            if (tl.count < kWindow) tl.count++;
            tl.written += kBlockFrames;
        }
    }
}

bool step(esp_err_t e, const char* what) {
    if (e == ESP_OK) return true;
    gError = String("the I2S bus did not start: ") + what + " " + esp_err_to_name(e);
    Serial.println(gError);
    return false;
}

bool startI2s() {
    board::I2sPins pins = board::current().pins();
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan.dma_desc_num = kDmaBuffers;
    chan.dma_frame_num = kBlockFrames;
    chan.auto_clear = true;  // silence, not the last block over and over, if the task is late
    if (!step(i2s_new_channel(&chan, &gTx, nullptr), "new channel")) return false;
    i2s_std_config_t cfg = {};
    cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(gRate.load());
    cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    cfg.gpio_cfg.mclk = pins.mclk >= 0 ? (gpio_num_t)pins.mclk : I2S_GPIO_UNUSED;
    cfg.gpio_cfg.bclk = (gpio_num_t)pins.bclk;
    cfg.gpio_cfg.ws = (gpio_num_t)pins.ws;
    cfg.gpio_cfg.dout = (gpio_num_t)pins.dout;
    cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
    if (!step(i2s_channel_init_std_mode(gTx, &cfg), "init")) return false;
    i2s_event_callbacks_t cbs = {};
    cbs.on_sent = onSent;
    if (!step(i2s_channel_register_event_callback(gTx, &cbs, nullptr), "event callback")) return false;
    return step(i2s_channel_enable(gTx), "enable");
}

void applySettings() {
    spk::Settings s = state::settings();
    board::Board& b = board::current();
    Lock dac(gDac);
    b.setOutput(board::outputFromName(s.output.c_str()));
    b.setVolume(s.volume);
    b.setMuted(s.muted);
}

}  // namespace

void begin() {
    gIo = xSemaphoreCreateMutex();
    gDac = xSemaphoreCreateMutex();
    if (!startI2s()) return;  // gError says which step
    delay(50);  // the DAC makes its clock from the bit clock: let it run
    board::Board& b = board::current();
    bool ok;
    {
        Lock dac(gDac);
        ok = b.init(gRate);
    }
    if (!ok) {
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

void setSource(Source* source) { gSource = source; }

bool setRate(int rate) {
    if (!gStarted) return false;
    if (rate == gRate) return true;
    if (rate != 44100 && rate != 48000) return false;
    esp_err_t e;
    {
        Lock io(gIo);  // the audio task is between two blocks
        i2s_channel_disable(gTx);
        i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG(rate);
        e = i2s_channel_reconfig_std_clock(gTx, &clk);
        portENTER_CRITICAL(&gMux);
        gSent = 0;
        gSentAt = 0;
        portEXIT_CRITICAL(&gMux);
        gRate = rate;
        gEpoch++;
        i2s_channel_enable(gTx);
    }
    delay(50);
    board::Board& b = board::current();
    {
        Lock dac(gDac);
        b.init(rate);  // the PLL of the DAC is set for the rate
    }
    applySettings();
    return e == ESP_OK;
}

bool ready() { return gStarted && board::current().ready(); }
int sampleRate() { return gRate; }
String error() { return gError; }

uint32_t blocksSent() { return gBlocks; }
uint32_t tonesPlayed() { return gTones; }
uint32_t dmaEvents() {
    portENTER_CRITICAL(&gMux);
    uint32_t n = gSent;
    portEXIT_CRITICAL(&gMux);
    return n;
}
int leadMs() { return gLeadMs; }
int positionFrames() { return gPosition; }
String diagnostics() {
    if (!gStarted) return String();
    Lock dac(gDac);
    return board::current().diagnostics();
}

void playTone(int channels) {
    if (channels >= 1 && channels <= 3) {
        gTones++;
        gToneRequest = channels;
    }
}

}  // namespace audio_out
