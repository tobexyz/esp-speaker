#include "sendspin_server.h"

#include <WiFi.h>
#include <esp_system.h>
#include <esp_timer.h>

#include "audio_out.h"
#include "event_log.h"
#include "link_rules.h"
#include "pairing.h"
#include "role_player.h"
#include "session.h"
#include "sp_base64.h"
#include "speaker_sink.h"
#include "state.h"
#include "identity.h"
#include "ws.h"

namespace sendspin_server {

namespace {

uint8_t gPrivate[32];
uint8_t gPublic[32];
std::string gClientId;
WiFiServer gServer(kPort);
volatile bool gDrop = false;  // set by the web server task, read by the serving task
std::string gLastClose;  // why the last connection ended: kept over the connections
SpeakerSink* gSink = nullptr;

// The commands of the server for the volume, the mute and the output delay are stored in the settings, which the audio output follows.
class SettingsObserver : public SinkObserver {
public:
    void onVolume(int percent) override {
        if (state::settings().volume == percent) return;
        sp::Json patch = sp::Json::object();
        patch.set("volume", sp::Json::integer(percent));
        apply(patch);
    }
    void onMuted(bool muted) override {
        if (state::settings().muted == muted) return;
        sp::Json patch = sp::Json::object();
        patch.set("muted", sp::Json::boolean(muted));
        apply(patch);
    }
    void onOutputDelayMs(int ms) override {
        if (state::settings().outputDelayMs == ms) return;
        sp::Json patch = sp::Json::object();
        patch.set("outputDelayMs", sp::Json::integer(ms));
        apply(patch);
    }

private:
    static void apply(const sp::Json& patch) {
        std::string err;
        state::changeSettings(patch, &err);
    }
};
SettingsObserver gSettingsObserver;

class Hooks : public sp::SessionHooks {
public:
    explicit Hooks(WiFiClient& client) : client_(client), failed_(false) {}

    void sendText(const std::string& text) override { write(sp::wsFrame(sp::kOpText, (const uint8_t*)text.data(), text.size())); }
    void sendBinary(const uint8_t* data, size_t len) override { write(sp::wsFrame(sp::kOpBinary, data, len)); }
    int64_t nowMicros() override { return esp_timer_get_time(); }
    void randomBytes(uint8_t* out, size_t len) override { esp_fill_random(out, len); }
    void recordsChanged() override { sendspin_device::pairing::saveRecords(); }
    void writeRaw(const std::vector<uint8_t>& bytes) { write(bytes); }
    bool failed() const { return failed_; }

private:
    void write(const std::vector<uint8_t>& bytes) {
        size_t off = 0;
        uint32_t started = millis();
        while (off < bytes.size() && !failed_) {
            size_t n = client_.write(bytes.data() + off, bytes.size() - off);
            if (n == 0) {
                if (millis() - started > 2000 || !client_.connected()) failed_ = true;  // a server that does not read
                delay(2);
            } else {
                off += n;
            }
        }
    }

    WiFiClient& client_;
    bool failed_;
};

// Reads the HTTP request of the upgrade. @return false on a timeout, a closed socket or a request that is too long
bool readRequest(WiFiClient& client, std::string& request, std::string& rest) {
    uint32_t started = millis();
    request.clear();
    while (millis() - started < 5000 && client.connected()) {
        int avail = client.available();
        if (avail <= 0) {
            delay(5);
            continue;
        }
        uint8_t buf[256];
        int n = client.read(buf, avail < (int)sizeof(buf) ? avail : (int)sizeof(buf));
        if (n <= 0) continue;
        request.append((const char*)buf, (size_t)n);
        size_t end = request.find("\r\n\r\n");
        if (end != std::string::npos) {
            rest = request.substr(end + 4);
            request.resize(end + 4);
            return true;
        }
        if (request.size() > 4096) return false;
    }
    return false;
}

void serve(WiFiClient client) {
    client.setNoDelay(true);
    client.setTimeout(2);
    state::Link link;
    link.connected = true;
    link.phase = "handshaking";
    link.clientId = gClientId;
    link.lastClose = gLastClose;
    state::publishLink(link);
    event_log::add("connection from %s", client.remoteIP().toString().c_str());

    std::string request, rest;
    Hooks hooks(client);
    if (readRequest(client, request, rest)) {
        sp::WsAccept accepted = sp::wsAccept(request, kPath);
        hooks.writeRaw(std::vector<uint8_t>(accepted.response.begin(), accepted.response.end()));
        event_log::add("WebSocket %s", accepted.ok ? "accepted" : "refused");
        if (accepted.ok) {
            spk::Settings settings = state::settings();
            sp::SessionConfig cfg;
            cfg.name = settings.deviceName;
            cfg.productName = "esp-speaker";
            cfg.softwareVersion = FW_VERSION;
            memcpy(cfg.staticPrivate, gPrivate, 32);
            memcpy(cfg.staticPublic, gPublic, 32);
            cfg.allowUnpaired = settings.allowUnpaired;
            memcpy(cfg.pairingPsk, sendspin_device::pairing::pairingPsk(), 32);
            cfg.hasPairingPsk = true;
            cfg.records = &sendspin_device::pairing::records();
            if (sendspin_device::pairing::codeAvailable()) {  // the static pairing code needs the BOOT button: it opens the pairing window
                cfg.staticCode = sendspin_device::pairing::staticCode();
                cfg.window = &sendspin_device::pairing::window();
            }
            sp::PlayerConfig pc;
            pc.bufferCapacity = (uint32_t)(gSink->ringBytes() < SpeakerSink::kAnnouncedCapacity ? gSink->ringBytes() : SpeakerSink::kAnnouncedCapacity);
            pc.supportsFlac = true;  // about half of the bytes of PCM: the Wi-Fi link carries less
            pc.volume = settings.volume;
            pc.muted = settings.muted;
            pc.outputDelayMs = settings.outputDelayMs;
            sp::Session session(cfg, hooks);
            sp::PlayerRole player(pc, *gSink);
            session.addRole(&player);
            sp::WsReader reader(1 << 16);
            session.start();
            uint32_t settingsSeen = state::settingsVersion();
            gSink->setOutputDelayMs(settings.outputDelayMs);
            if (!rest.empty()) reader.feed((const uint8_t*)rest.data(), rest.size());
            uint32_t lastPublish = 0;
            bool ended = false;
            bool replaced = false;  // a new connection waits and this one was silent: it is given up
            std::string lastPhase;
            bool lastStreaming = false, lastPlayback = false;
            uint32_t lastUnderruns = 0, lastResyncs = 0, lastDecodeErrors = 0;
            // the flow of the data, to see a stall: bytes in the last 5 s, the longest wait between two reads
            uint32_t rxBytes = 0, maxGap = 0, lastRx = millis(), rxReport = millis();
            while (!ended && client.connected() && !hooks.failed()) {
                if (gDrop) {  // a pairing was removed or the pairing key renewed on the page: the server has to connect again
                    gDrop = false;
                    gLastClose = "pairing changed on the device";
                    break;
                }
                int avail = client.available();
                if (avail > 0) {
                    uint8_t buf[2048];
                    int n = client.read(buf, avail < (int)sizeof(buf) ? avail : (int)sizeof(buf));
                    if (n > 0) {
                        uint32_t t = millis();
                        if (t - lastRx > maxGap) maxGap = t - lastRx;
                        lastRx = t;
                        rxBytes += (uint32_t)n;
                        reader.feed(buf, (size_t)n);
                    }
                } else {
                    delay(1);
                }
                while (!ended) {
                    sp::WsReader::Event e = reader.next();
                    if (e == sp::WsReader::None) break;
                    if (e == sp::WsReader::Message) {
                        session.onMessage(reader.isText(), reader.data().data(), reader.data().size());
                    } else if (e == sp::WsReader::Ping) {
                        hooks.writeRaw(sp::wsFrame(sp::kOpPong, reader.data().data(), reader.data().size()));
                    } else if (e == sp::WsReader::Pong) {
                        // nothing to do
                    } else {
                        ended = true;  // a close frame or a violation of the framing
                    }
                    if (session.closed()) ended = true;
                }
                session.tick();
                if (session.closed()) ended = true;
                gSink->setClock(session.hasClock(), session.hasClock() ? -session.localTimeOfServer(0) : 0);
                // the volume, the mute and the delay were changed on the device (the web page): the server is told
                uint32_t version = state::settingsVersion();
                if (version != settingsSeen) {
                    settingsSeen = version;
                    spk::Settings cur = state::settings();
                    if (cur.volume != player.volume()) player.setVolume(cur.volume);
                    if (cur.muted != player.muted()) player.setMuted(cur.muted);
                    if (cur.outputDelayMs != player.outputDelayMs()) player.setOutputDelayMs(cur.outputDelayMs);
                    gSink->setOutputDelayMs(cur.outputDelayMs);
                }
                if (millis() - rxReport >= 5000) {
                    uint32_t t = millis();
                    if (t - lastRx > maxGap) maxGap = t - lastRx;
                    if (player.streaming()) {
                        SpeakerSink::Snapshot snap = gSink->snapshot();
                        event_log::add("rx %lu KB in %lu ms, longest wait %lu ms, queued %d ms, rssi %d", (unsigned long)(rxBytes / 1024), (unsigned long)(t - rxReport),
                                       (unsigned long)maxGap, snap.queuedMs, WiFi.RSSI());
                    }
                    rxBytes = 0;
                    maxGap = 0;
                    rxReport = t;
                }
                // a server that was reachable a moment ago but whose frames stopped is found by the idle limit of the session
                uint32_t now = millis();
                if (now - lastPublish >= 500) {
                    lastPublish = now;
                    static const char* names[] = {"idle", "waiting for server/init", "handshaking", "waiting for hello", "waiting for activation", "active", "closed"};
                    link.phase = names[(int)session.phase()];
                    link.server = session.serverName();
                    link.paired = session.paired();
                    link.pairingResult = session.pairingResult();
                    link.awaitingGesture = session.awaitingGesture();
                    link.codeAttempt = session.codeAttempt();
                    link.role = session.roleActive();
                    link.playback = session.playback();
                    link.clock = session.hasClock();
                    link.frames = session.frames();
                    link.streaming = player.streaming();
                    link.chunks = player.stats().chunks;
                    link.dropped = player.stats().dropped;
                    link.overflow = player.stats().overflow;
                    link.flac = player.flac();
                    link.decodeErrors = player.stats().decodeErrors;
                    link.wireKB = (uint32_t)(player.stats().wireBytes / 1024);
                    link.pcmKB = (uint32_t)(player.stats().bytes / 1024);
                    link.minBufferMs = player.minBufferMs();
                    SpeakerSink::Snapshot snap = gSink->snapshot();
                    link.rate = snap.rate;
                    link.playing = snap.playing;
                    link.queuedMs = snap.queuedMs;
                    link.errorUs = snap.stats.errorMicros;
                    link.softInserted = snap.stats.softInserted;
                    link.softDropped = snap.stats.softDropped;
                    link.resyncs = snap.stats.resyncs;
                    link.underruns = snap.stats.underruns;
                    link.lateDropped = snap.stats.lateDropped;
                    if (link.phase != lastPhase) {
                        lastPhase = link.phase;
                        event_log::add("phase: %s%s%s", link.phase.c_str(), link.server.empty() ? "" : ", server ", link.server.c_str());
                    }
                    if (link.streaming != lastStreaming || link.playback != lastPlayback) {
                        lastStreaming = link.streaming;
                        lastPlayback = link.playback;
                        event_log::add("playback %s, stream %s%s", link.playback ? "on" : "off", link.streaming ? "on" : "off", link.streaming ? (player.flac() ? " (FLAC)" : " (PCM)") : "");
                    }
                    if (link.decodeErrors != lastDecodeErrors) {
                        lastDecodeErrors = link.decodeErrors;
                        event_log::add("FLAC chunks that did not decode: %lu", (unsigned long)link.decodeErrors);
                    }
                    if (link.underruns != lastUnderruns || link.resyncs != lastResyncs) {
                        lastUnderruns = link.underruns;
                        lastResyncs = link.resyncs;
                        event_log::add("underruns %lu, resyncs %lu, late frames dropped %lu, queued %d ms", (unsigned long)link.underruns, (unsigned long)link.resyncs,
                                       (unsigned long)link.lateDropped, link.queuedMs);
                    }
                    link.offsetUs = session.hasClock() ? -session.localTimeOfServer(0) : 0;
                    link.aheadMs = session.hasClock() && gSink->lastChunkTimestamp() != 0 ? (gSink->lastChunkTimestamp() - session.serverNowMicros()) / 1000 : 0;
                    state::publishLink(link);
                }
                // a second server that connects meanwhile is turned away (one server at a time), unless the one that is served has gone quiet: a server that was
                // restarted comes back at once instead of after the idle limit of the session
                if (gServer.hasClient()) {
                    if (sendspin_device::newConnectionTakesOver(true, millis() - lastRx, session.phase() == sp::Session::Active, session.playback())) {
                        replaced = true;
                        ended = true;  // the one that waits is accepted by the loop of the task
                    } else {
                        WiFiClient extra = gServer.available();
                        extra.stop();
                    }
                }
            }
            if (replaced) {
                link.lastClose = "replaced by a new connection (the old server was silent or asked for no playback)";
            } else if (session.closed()) {
                link.lastClose = session.closeReason();
            } else if (!client.connected()) {
                link.lastClose = "the server closed the connection";
            } else if (hooks.failed()) {
                link.lastClose = "the server does not read";
            } else {
                link.lastClose = "closed by the server";
            }
            gLastClose = link.lastClose;
            event_log::add("connection ended: %s", link.lastClose.c_str());
            session.onDisconnected();
            gSink->end();
            gSink->setClock(false, 0);
        }
    } else {
        event_log::add("no WebSocket request");
    }
    client.stop();
    link.connected = false;
    link.phase = "idle";
    link.role = link.playback = link.clock = link.streaming = link.playing = false;
    state::publishLink(link);
}

void task(void*) {
    gServer.begin();
    gServer.setNoDelay(true);
    state::Link idle;
    idle.phase = "idle";
    idle.clientId = gClientId;
    state::publishLink(idle);
    while (true) {
        WiFiClient client = gServer.available();
        if (client) {
            serve(client);
        } else {
            delay(20);
        }
    }
}

}  // namespace

const char* clientId() { return gClientId.c_str(); }

void dropConnection() { gDrop = true; }

void start() {
    static bool started = false;
    if (started) return;
    started = true;
    gSink = new SpeakerSink();
    gSink->setObserver(&gSettingsObserver);
    audio_out::setSource(gSink);
    sendspin_device::loadIdentity(gPrivate, gPublic);
    gClientId = sp::base64UrlEncode(gPublic, 32);
#if CONFIG_FREERTOS_UNICORE
    xTaskCreate(task, "sendspin", 16384, nullptr, 3, nullptr);
#else
    xTaskCreatePinnedToCore(task, "sendspin", 16384, nullptr, 3, nullptr, 0);
#endif
}

}  // namespace sendspin_server
