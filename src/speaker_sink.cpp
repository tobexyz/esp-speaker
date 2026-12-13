#include "speaker_sink.h"

#include <esp_heap_caps.h>

#include "event_log.h"
#include "state.h"

namespace {
const size_t kRingBytes = 3 * 1024 * 1024;   // 16 s of 48 kHz stereo (decoded FLAC is about twice the bytes the server counts), in PSRAM
const size_t kRingBytesNoPsram = 96 * 1024;  // 0.5 s, in the heap
}  // namespace

SpeakerSink::SpeakerSink() {
    mutex_ = xSemaphoreCreateMutex();
    ringBytes_ = kRingBytes;
    ring_ = (uint8_t*)heap_caps_malloc(ringBytes_, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (ring_ == nullptr) {
        ringBytes_ = kRingBytesNoPsram;
        ring_ = (uint8_t*)heap_caps_malloc(ringBytes_, MALLOC_CAP_8BIT);
    }
    if (ring_ == nullptr) {
        ringBytes_ = 0;
        return;
    }
    ctrl_ = new sp::SyncController(ring_, ringBytes_);
    ctrl_->reserve(240);
}

bool SpeakerSink::start(const sp::PcmFormat& format) {
    if (ctrl_ == nullptr || format.channels != 2 || format.bitDepth != 16 || (format.sampleRate != 44100 && format.sampleRate != 48000)) {
        event_log::add("stream refused: %d Hz, %d channels, %d bit", format.sampleRate, format.channels, format.bitDepth);
        return false;
    }
    if (format.sampleRate != audio_out::sampleRate()) {
        uint32_t t = millis();
        bool ok = audio_out::setRate(format.sampleRate);
        event_log::add("switch to %d Hz: %s (%lu ms)", format.sampleRate, ok ? "ok" : "failed", (unsigned long)(millis() - t));
        if (!ok) return false;
    }
    state::Guard g(mutex_);
    ctrl_->begin(format);
    rate_ = format.sampleRate;
    event_log::add("stream start %d Hz, %d channels, %d bit", format.sampleRate, format.channels, format.bitDepth);
    return true;
}

bool SpeakerSink::chunk(int64_t ts, const uint8_t* pcm, size_t len) {
    if (ctrl_ == nullptr) return false;
    lastChunkTs_ = ts;
    state::Guard g(mutex_);
    return ctrl_->push(ts, pcm, len);
}

void SpeakerSink::clear(bool hasFrom, int64_t from) {
    if (ctrl_ == nullptr) return;
    event_log::add("stream clear%s", hasFrom ? " from a time" : "");
    state::Guard g(mutex_);
    ctrl_->clear(hasFrom, from);
}

void SpeakerSink::end() {
    if (ctrl_ == nullptr) return;
    event_log::add("stream end");
    state::Guard g(mutex_);
    ctrl_->end();
}

void SpeakerSink::setVolume(int percent) {
    if (state::settings().volume == percent) return;
    sp::Json patch = sp::Json::object();
    patch.set("volume", sp::Json::integer(percent));
    std::string err;
    state::changeSettings(patch, &err);
}

void SpeakerSink::setMuted(bool muted) {
    if (state::settings().muted == muted) return;
    sp::Json patch = sp::Json::object();
    patch.set("muted", sp::Json::boolean(muted));
    std::string err;
    state::changeSettings(patch, &err);
}

void SpeakerSink::setOutputDelayMs(int ms) {
    delayMs_ = ms;
    if (state::settings().outputDelayMs == ms) return;
    sp::Json patch = sp::Json::object();
    patch.set("outputDelayMs", sp::Json::integer(ms));
    std::string err;
    state::changeSettings(patch, &err);
}

void SpeakerSink::setClock(bool has, int64_t offsetMicros) {
    portENTER_CRITICAL(&clockMux_);
    hasClock_ = has;
    offset_ = offsetMicros;
    portEXIT_CRITICAL(&clockMux_);
}

void SpeakerSink::render(int16_t* out, size_t frames, int64_t localFirst) {
    bool has;
    int64_t offset;
    portENTER_CRITICAL(&clockMux_);
    has = hasClock_;
    offset = offset_;
    portEXIT_CRITICAL(&clockMux_);
    if (ctrl_ == nullptr || !has) {
        memset(out, 0, frames * 4);
        return;
    }
    // the time of the server's clock at which the first frame must be heard: where it leaves the bus plus the delay behind the bus
    int64_t serverTime = localFirst + offset + (int64_t)delayMs_.load() * 1000;
    state::Guard g(mutex_);
    ctrl_->render(out, frames, serverTime);
}

SpeakerSink::Snapshot SpeakerSink::snapshot() {
    Snapshot s;
    if (ctrl_ == nullptr) return s;
    state::Guard g(mutex_);
    s.playing = ctrl_->playing();
    s.rate = rate_;
    s.stats = ctrl_->stats();
    s.queuedMs = rate_ > 0 ? (int)(ctrl_->queuedFrames() * 1000 / (size_t)rate_) : 0;
    return s;
}
