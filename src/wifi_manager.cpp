#include "wifi_manager.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include "sendspin_server.h"
#include "state.h"
#include "store.h"

namespace wifi_manager {

namespace {

DNSServer dns;
Mode gMode = Connecting;
bool gApUp = false;
bool gMdnsUp = false;
uint32_t gConnectStarted = 0;
uint32_t gLostSince = 0;
String gApName;
String gHost;

const uint32_t kConnectMillis = 20000;
const uint32_t kFallbackMillis = 120000;

String makeHostname(const std::string& name) {
    String h;
    for (char c : name) {
        if (isalnum((unsigned char)c)) h += (char)tolower(c);
        else if (c == ' ' || c == '-' || c == '_') h += '-';
    }
    while (h.startsWith("-")) h.remove(0, 1);
    while (h.endsWith("-")) h.remove(h.length() - 1);
    if (h.length() == 0) h = "sendspin-speaker";
    return h;
}

void startAccessPoint() {
    if (gApUp) return;
    uint8_t m[6];
    WiFi.macAddress(m);
    char buf[32];
    snprintf(buf, sizeof(buf), "Speaker-%02X%02X", m[4], m[5]);
    gApName = buf;
    WiFi.mode(WIFI_AP_STA);  // the station side stays on: the scan of networks and the reconnect
    WiFi.softAP(gApName.c_str());  // an open network: it only exists for the setup
    delay(100);
    dns.setErrorReplyCode(DNSReplyCode::NoError);
    dns.start(53, "*", WiFi.softAPIP());  // every name leads to the setup page: the captive portal
    gApUp = true;
}

void stopAccessPoint() {
    if (!gApUp) return;
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    gApUp = false;
}

void startServices() {
    if (!gMdnsUp) {
        gHost = makeHostname(state::settings().deviceName);
        if (MDNS.begin(gHost.c_str())) {
            MDNS.addService("http", "tcp", 80);
            MDNS.addService("sendspin", "tcp", sendspin_server::kPort);
            MDNS.addServiceTxt("sendspin", "tcp", "path", sendspin_server::kPath);
            MDNS.addServiceTxt("sendspin", "tcp", "name", state::settings().deviceName.c_str());
            gMdnsUp = true;
        }
    }
    sendspin_server::start();
}

}  // namespace

void begin() {
    store::Wifi w = store::loadWifi();
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);  // the modem sleep delays packets by up to 100 ms: audio needs a steady flow
    gHost = makeHostname(state::settings().deviceName);
    WiFi.setHostname(gHost.c_str());
    if (w.ssid.length() == 0) {
        startAccessPoint();
        gMode = AccessPoint;
        startServices();
        return;
    }
    WiFi.mode(WIFI_STA);
    WiFi.begin(w.ssid.c_str(), w.password.c_str());
    gConnectStarted = millis();
    gMode = Connecting;
}

void loop() {
    if (gApUp) dns.processNextRequest();
    bool connected = WiFi.status() == WL_CONNECTED;
    uint32_t now = millis();
    if (gMode == Connecting) {
        if (connected) {
            gMode = Station;
            gLostSince = 0;
            startServices();
        } else if (now - gConnectStarted > kConnectMillis) {
            startAccessPoint();  // the network does not answer: the setup is offered, the connection is still tried
            gMode = AccessPoint;
            startServices();
        }
        return;
    }
    if (gMode == AccessPoint) {
        if (connected && store::loadWifi().ssid.length() > 0) {
            // the network came back (or the first connection succeeded): the setup network is not needed any more
            gLostSince = 0;
            if (now - gConnectStarted > 5000) {
                stopAccessPoint();
                gMode = Station;
                MDNS.end();  // announced on the access point only so far: announce on the network
                gMdnsUp = false;
                startServices();
            }
        }
        return;
    }
    // station
    if (connected) {
        gLostSince = 0;
    } else {
        if (gLostSince == 0) gLostSince = now;
        if (now - gLostSince > kFallbackMillis) {
            startAccessPoint();
            gMode = AccessPoint;
            gConnectStarted = now;
        }
    }
}

Mode mode() { return gMode; }
bool online() { return WiFi.status() == WL_CONNECTED; }
bool accessPointActive() { return gApUp; }
String accessPointName() { return gApName; }
String ssid() { return WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String(""); }
String ip() {
    if (WiFi.status() == WL_CONNECTED) return WiFi.localIP().toString();
    if (gApUp) return WiFi.softAPIP().toString();
    return String("");
}
int rssi() { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }
String hostname() { return gHost; }
String mac() { return WiFi.macAddress(); }

int scan(String ssids[], int rssis[], bool secured[], int max) {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_FAILED) {
        WiFi.scanNetworks(true);
        return -1;
    }
    if (n == WIFI_SCAN_RUNNING) return -1;
    int count = n < max ? n : max;
    for (int i = 0; i < count; i++) {
        ssids[i] = WiFi.SSID(i);
        rssis[i] = WiFi.RSSI(i);
        secured[i] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    }
    WiFi.scanDelete();
    return count;
}

}  // namespace wifi_manager
