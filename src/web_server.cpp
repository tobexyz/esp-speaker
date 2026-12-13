#include "web_server.h"

#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include "json.h"
#include "audio_out.h"
#include "board.h"
#include "event_log.h"
#include "sendspin_server.h"
#include "state.h"
#include "store.h"
#include "web_page.h"
#include "wifi_manager.h"

namespace web_server {

namespace {

WebServer server(80);
uint32_t gRestartAt = 0;
uint32_t gButtonSince = 0;

int gButtonPin = -1;  // the button of the board that is pulled low when pressed (the BOOT button)

bool authorized() {
    std::string pw = state::settings().webPassword;
    if (pw.empty()) return true;
    if (server.authenticate("admin", pw.c_str())) return true;
    server.requestAuthentication(BASIC_AUTH, "Sendspin Speaker");
    return false;
}

void sendJson(int code, const sp::Json& json) { server.send(code, "application/json", json.dump().c_str()); }

void sendError(int code, const char* text) {
    sp::Json j = sp::Json::object();
    j.set("ok", sp::Json::boolean(false));
    j.set("error", sp::Json::string(text));
    sendJson(code, j);
}

bool readBody(sp::Json& out) {
    String body = server.arg("plain");
    if (body.length() == 0 || body.length() > 4096) return false;
    return sp::Json::parse(body.c_str(), body.length(), out);
}

void restartSoon() { gRestartAt = millis() + 1200; }

void redirectToPortal() {
    server.sendHeader("Location", String("http://") + wifi_manager::ip() + "/", true);
    server.send(302, "text/plain", "");
}

// The captive portal: the probes of the phones and computers that ask whether the network has internet. A redirect makes them open the page.
void probe() {
    if (wifi_manager::accessPointActive()) {
        redirectToPortal();
    } else {
        server.send(204, "text/plain", "");
    }
}

void handleRoot() {
    if (wifi_manager::accessPointActive() && server.hostHeader() != wifi_manager::ip() && server.hostHeader().indexOf(".local") < 0) {
        redirectToPortal();
        return;
    }
    if (!authorized()) return;
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html", INDEX_HTML);
}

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

void handleWifiScan() {
    if (!authorized()) return;
    String ssids[24];
    int rssis[24];
    bool secured[24];
    int n = wifi_manager::scan(ssids, rssis, secured, 24);
    sp::Json j = sp::Json::object();
    if (n < 0) {
        j.set("scanning", sp::Json::boolean(true));
        return sendJson(200, j);
    }
    j.set("scanning", sp::Json::boolean(false));
    sp::Json list = sp::Json::array();
    for (int i = 0; i < n; i++) {
        sp::Json o = sp::Json::object();
        o.set("ssid", sp::Json::string(ssids[i].c_str()));
        o.set("rssi", sp::Json::integer(rssis[i]));
        o.set("secured", sp::Json::boolean(secured[i]));
        list.push(o);
    }
    j.set("networks", list);
    sendJson(200, j);
}

void handleWifiSave() {
    if (!authorized()) return;
    sp::Json body;
    if (!readBody(body) || !body.isObject()) return sendError(400, "the body is not a JSON object");
    const sp::Json* ssid = body.get("ssid");
    const sp::Json* pass = body.get("password");
    if (ssid == nullptr || !ssid->isString() || ssid->asString().empty() || ssid->asString().size() > 32) return sendError(400, "the network name must have 1 to 32 bytes");
    std::string p = pass != nullptr && pass->isString() ? pass->asString() : "";
    if (!p.empty() && (p.size() < 8 || p.size() > 63)) return sendError(400, "the password must have 8 to 63 characters (or none for an open network)");
    store::saveWifi(ssid->asString().c_str(), p.c_str());
    sp::Json j = sp::Json::object();
    j.set("ok", sp::Json::boolean(true));
    sendJson(200, j);
    restartSoon();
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

void handleReboot() {
    if (!authorized()) return;
    sp::Json j = sp::Json::object();
    j.set("ok", sp::Json::boolean(true));
    sendJson(200, j);
    restartSoon();
}

void handleReset() {
    if (!authorized()) return;
    state::resetSettings();
    store::factoryReset();
    sp::Json j = sp::Json::object();
    j.set("ok", sp::Json::boolean(true));
    sendJson(200, j);
    restartSoon();
}

void handleUpdateDone() {
    if (!authorized()) return;
    bool ok = !Update.hasError();
    sp::Json j = sp::Json::object();
    j.set("ok", sp::Json::boolean(ok));
    sendJson(ok ? 200 : 500, j);
    if (ok) restartSoon();
}

void handleUpdateData() {
    std::string pw = state::settings().webPassword;
    if (!pw.empty() && !server.authenticate("admin", pw.c_str())) return;  // the answer of the final handler asks for the password
    HTTPUpload& up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
        Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (up.status == UPLOAD_FILE_WRITE) {
        Update.write(up.buf, up.currentSize);
    } else if (up.status == UPLOAD_FILE_END) {
        Update.end(true);
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        Update.abort();
    }
}

void handleNotFound() {
    if (wifi_manager::accessPointActive()) {
        redirectToPortal();  // any other name or path on the setup network leads to the page
        return;
    }
    server.send(404, "text/plain", "Not found");
}

}  // namespace

void begin() {
    gButtonPin = board::current().buttonPin();
    if (gButtonPin >= 0) pinMode(gButtonPin, INPUT_PULLUP);
    server.on("/", HTTP_GET, handleRoot);
    server.on("/api/status", HTTP_GET, handleStatus);
    server.on("/api/settings", HTTP_GET, handleSettingsGet);
    server.on("/api/settings", HTTP_POST, handleSettingsPost);
    server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
    server.on("/api/wifi", HTTP_POST, handleWifiSave);
    server.on("/api/tone", HTTP_POST, handleTone);
    server.on("/api/reboot", HTTP_POST, handleReboot);
    server.on("/api/reset", HTTP_POST, handleReset);
    server.on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateData);
    // the probes of the operating systems for a captive portal
    for (const char* path : {"/generate_204", "/gen_204", "/hotspot-detect.html", "/library/test/success.html", "/connecttest.txt", "/ncsi.txt", "/redirect",
                             "/canonical.html", "/success.txt", "/fwlink"}) {
        server.on(path, HTTP_GET, probe);
    }
    server.onNotFound(handleNotFound);
    server.begin();
}

void loop() {
    server.handleClient();
    if (gRestartAt != 0 && (int32_t)(millis() - gRestartAt) >= 0) ESP.restart();
    // the BOOT button held for 10 seconds: the settings and the network are erased (the way back when the web password is lost)
    if (gButtonPin >= 0 && digitalRead(gButtonPin) == LOW) {
        if (gButtonSince == 0) gButtonSince = millis();
        if (millis() - gButtonSince > 10000) {
            store::factoryReset();
            ESP.restart();
        }
    } else {
        gButtonSince = 0;
    }
}

}  // namespace web_server
