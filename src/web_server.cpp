#include "web_server.h"

#include <esp_system.h>

#include "audio_out.h"
#include "board.h"
#include "event_log.h"
#include "sendspin_server.h"
#include "speaker_page.h"
#include "state.h"
#include "pairing_web.h"
#include "web_core.h"
#include "web_json.h"
#include "wifi_manager.h"

namespace web_server {

namespace {

using sendspin_device::web::authorized;
using sendspin_device::web::readBody;
using sendspin_device::web::sendError;
using sendspin_device::web::sendJson;
using sendspin_device::web::server;

void handleStatus() {
    if (!authorized()) return;
    spk::Settings s = state::settings();
    sp::Json j = sp::Json::object();
    j.set("fw", sp::Json::string(FW_VERSION));
    j.set("name", sp::Json::string(s.deviceName));
    j.set("uptime", sp::Json::integer(millis() / 1000));
    j.set("heap", sp::Json::integer(ESP.getFreeHeap()));
    j.set("psram", sp::Json::integer(ESP.getFreePsram()));
    sp::Json w = sp::Json::object();
    w.set("ssid", sp::Json::string(wifi_manager::ssid().c_str()));
    w.set("ap", sp::Json::string(wifi_manager::accessPointActive() ? wifi_manager::accessPointName().c_str() : ""));
    w.set("ip", sp::Json::string(wifi_manager::ip().c_str()));
    w.set("rssi", sp::Json::integer(wifi_manager::rssi()));
    w.set("host", sp::Json::string(wifi_manager::hostname().c_str()));
    w.set("bssid", sp::Json::string(wifi_manager::bssid().c_str()));
    w.set("mac", sp::Json::string(wifi_manager::mac().c_str()));
    j.set("wifi", w);
    sp::Json au = sp::Json::object();
    au.set("board", sp::Json::string(board::current().name()));
    au.set("ready", sp::Json::boolean(audio_out::ready()));
    au.set("error", sp::Json::string(audio_out::error().c_str()));
    au.set("rate", sp::Json::integer(audio_out::sampleRate()));
    au.set("blocks", sp::Json::integer(audio_out::blocksSent()));
    au.set("tones", sp::Json::integer(audio_out::tonesPlayed()));
    au.set("dmaEvents", sp::Json::integer(audio_out::dmaEvents()));
    au.set("leadMs", sp::Json::integer(audio_out::leadMs()));
    au.set("position", sp::Json::integer(audio_out::positionFrames()));
    au.set("diag", sp::Json::string(audio_out::diagnostics().c_str()));
    au.set("output", sp::Json::string(s.output));
    au.set("volume", sp::Json::integer(s.volume));
    au.set("muted", sp::Json::boolean(s.muted));
    j.set("audio", au);
    state::Link l = state::link();
    sp::Json d = sp::Json::object();
    d.set("port", sp::Json::integer(sendspin_server::kPort));
    d.set("connected", sp::Json::boolean(l.connected));
    d.set("phase", sp::Json::string(l.phase));
    d.set("server", sp::Json::string(l.server));
    d.set("role", sp::Json::boolean(l.role));
    d.set("playback", sp::Json::boolean(l.playback));
    d.set("clock", sp::Json::boolean(l.clock));
    d.set("frames", sp::Json::integer(l.frames));
    d.set("lastClose", sp::Json::string(l.lastClose));
    d.set("paired", sp::Json::boolean(l.paired));
    d.set("pairingResult", sp::Json::string(l.pairingResult));
    d.set("awaitingGesture", sp::Json::boolean(l.awaitingGesture));
    d.set("codeAttempt", sp::Json::boolean(l.codeAttempt));
    d.set("clientId", sp::Json::string(sendspin_server::clientId()));
    d.set("streaming", sp::Json::boolean(l.streaming));
    d.set("chunks", sp::Json::integer(l.chunks));
    d.set("dropped", sp::Json::integer(l.dropped));
    d.set("overflow", sp::Json::integer(l.overflow));
    d.set("flac", sp::Json::boolean(l.flac));
    d.set("decodeErrors", sp::Json::integer(l.decodeErrors));
    d.set("wireKB", sp::Json::integer(l.wireKB));
    d.set("pcmKB", sp::Json::integer(l.pcmKB));
    d.set("minBufferMs", sp::Json::integer(l.minBufferMs));
    j.set("sendspin", d);
    sp::Json y = sp::Json::object();
    y.set("rate", sp::Json::integer(l.rate));
    y.set("playing", sp::Json::boolean(l.playing));
    y.set("queuedMs", sp::Json::integer(l.queuedMs));
    y.set("errorUs", sp::Json::integer(l.errorUs));
    y.set("softInserted", sp::Json::integer(l.softInserted));
    y.set("softDropped", sp::Json::integer(l.softDropped));
    y.set("resyncs", sp::Json::integer(l.resyncs));
    y.set("underruns", sp::Json::integer(l.underruns));
    y.set("offsetUs", sp::Json::integer(l.offsetUs));
    y.set("aheadMs", sp::Json::integer(l.aheadMs));
    y.set("lateDropped", sp::Json::integer((int64_t)l.lateDropped));
    j.set("sync", y);
    sp::Json log = sp::Json::array();
    for (const std::string& line : event_log::lines()) log.push(sp::Json::string(line));
    j.set("log", log);
    sendJson(200, j);
}

void handleSettingsGet() {
    if (!authorized()) return;
    sendJson(200, state::settings().toJson(false));
}

void handleSettingsPost() {
    if (!authorized()) return;
    sp::Json patch;
    if (!readBody(patch)) return sendError(400, "the body is not a JSON object");
    std::string before = state::settings().deviceName;
    std::string err;
    if (!state::changeSettings(patch, &err)) return sendError(400, err.c_str());
    sp::Json j = sp::Json::object();
    j.set("ok", sp::Json::boolean(true));
    spk::Settings now = state::settings();
    j.set("settings", now.toJson(false));
    j.set("needsRestart", sp::Json::boolean(before != now.deviceName));
    sendJson(200, j);
}

void handleTone() {
    if (!authorized()) return;
    sp::Json body;
    if (!readBody(body) || !body.isObject()) return sendError(400, "the body is not a JSON object");
    const sp::Json* ch = body.get("channel");
    std::string c = ch != nullptr && ch->isString() ? ch->asString() : "both";
    if (c != "left" && c != "right" && c != "both") return sendError(400, "channel must be left, right or both");
    if (!audio_out::ready()) return sendError(503, "the DAC is not ready");
    audio_out::playTone(c == "left" ? 1 : c == "right" ? 2 : 3);
    sp::Json j = sp::Json::object();
    j.set("ok", sp::Json::boolean(true));
    sendJson(200, j);
}

}  // namespace

void begin() {
    web_core::begin(kSpeakerPage);
    sendspin_device::pairing_web::begin([] { sendspin_server::dropConnection(); });  // a pairing was removed or the key renewed: the server has to connect again
    server().on("/api/status", HTTP_GET, handleStatus);
    server().on("/api/settings", HTTP_GET, handleSettingsGet);
    server().on("/api/settings", HTTP_POST, handleSettingsPost);
    server().on("/api/tone", HTTP_POST, handleTone);
    web_core::start();
}

void loop() { web_core::loop(); }

}  // namespace web_server
