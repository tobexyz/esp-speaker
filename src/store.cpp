#include "store.h"

#include <Preferences.h>
#include <esp_system.h>

#include "curve25519.h"

namespace store {

static const char* kNs = "speaker";

void loadSettings(spk::Settings& out) {
    Preferences p;
    out = spk::Settings();
    if (!p.begin(kNs, true)) return;
    String text = p.getString("settings", "");
    p.end();
    if (text.length() == 0) return;
    sp::Json json;
    if (!sp::Json::parse(text.c_str(), text.length(), json)) return;
    spk::Settings loaded;
    if (loaded.apply(json, nullptr)) out = loaded;  // a damaged or out of range value: all the defaults
}

void saveSettings(const spk::Settings& settings) {
    Preferences p;
    if (!p.begin(kNs, false)) return;
    p.putString("settings", settings.toJson(true).dump().c_str());
    p.end();
}

Wifi loadWifi() {
    Preferences p;
    Wifi w;
    if (!p.begin(kNs, true)) return w;
    w.ssid = p.getString("ssid", "");
    w.password = p.getString("pass", "");
    p.end();
    return w;
}

void saveWifi(const String& ssid, const String& password) {
    Preferences p;
    if (!p.begin(kNs, false)) return;
    p.putString("ssid", ssid);
    p.putString("pass", password);
    p.end();
}

void loadIdentity(uint8_t priv[32], uint8_t pub[32]) {
    Preferences p;
    p.begin(kNs, false);
    if (p.getBytesLength("idkey") == 32) {
        p.getBytes("idkey", priv, 32);
    } else {
        esp_fill_random(priv, 32);
        p.putBytes("idkey", priv, 32);
    }
    p.end();
    sp::x25519Base(pub, priv);
}

void factoryReset() {
    Preferences p;
    if (!p.begin(kNs, false)) return;
    p.remove("settings");
    p.remove("ssid");
    p.remove("pass");
    p.end();
}

}  // namespace store
