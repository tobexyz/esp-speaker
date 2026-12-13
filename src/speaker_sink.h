// The player of the speaker: the sink that the Sendspin player role talks to, and the source of the audio output. It owns the ring buffer (in PSRAM) and the sync
// controller, and sits between the network task (chunks, clear, end, volume commands) and the audio task (a block every 5 ms).
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <atomic>

#include "audio_out.h"
#include "role_player.h"
#include "sync.h"

class SpeakerSink : public sp::PlayerSink, public audio_out::Source {
public:
    SpeakerSink();

    /// The bytes of PCM that the ring takes. The player announces less as its buffer capacity ({@link kAnnouncedCapacity}): FLAC is counted by the server as it
    /// is sent, and decoded it is about twice as much.
    size_t ringBytes() const { return ringBytes_; }
    static constexpr size_t kAnnouncedCapacity = 1024 * 1024;
    bool ok() const { return ctrl_ != nullptr; }

    // the player role (network task)
    bool start(const sp::PcmFormat& format) override;
    bool chunk(int64_t serverTimestampMicros, const uint8_t* pcm, size_t len) override;
    void clear(bool hasFrom, int64_t fromServerTimestampMicros) override;
    void end() override;
    void setVolume(int percent) override;
    void setMuted(bool muted) override;
    void setOutputDelayMs(int ms) override;

    /// The clock of the server as the session has it: server time minus local time. Call often from the network task.
    void setClock(bool has, int64_t offsetMicros);

    // the audio task
    void render(int16_t* out, size_t frames, int64_t localTimeOfFirstFrameMicros) override;

    struct Snapshot {
        bool playing = false;
        int rate = 0;
        int queuedMs = 0;
        sp::SyncController::Stats stats;
    };
    Snapshot snapshot();
    /// The server timestamp of the last chunk that arrived.
    int64_t lastChunkTimestamp() const { return lastChunkTs_.load(); }

private:
    uint8_t* ring_ = nullptr;
    size_t ringBytes_ = 0;
    sp::SyncController* ctrl_ = nullptr;
    SemaphoreHandle_t mutex_;
    portMUX_TYPE clockMux_ = portMUX_INITIALIZER_UNLOCKED;
    bool hasClock_ = false;
    int64_t offset_ = 0;
    std::atomic<int> delayMs_{0};
    int rate_ = 0;
    std::atomic<int64_t> lastChunkTs_{0};
};
