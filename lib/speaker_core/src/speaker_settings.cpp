#include "speaker_settings.h"

namespace spk {

namespace {

bool fail(std::string* error, const std::string& what) {
    if (error) *error = what;
    return false;
}

bool getInt(const sp::Json& patch, const char* key, int lo, int hi, int& out, std::string* error, bool& bad) {
    const sp::Json* v = patch.get(key);
    if (v == nullptr) return false;
    if (!v->isInt() || v->asInt() < lo || v->asInt() > hi) {
        bad = true;
        fail(error, std::string(key) + " must be a whole number from " + std::to_string(lo) + " to " + std::to_string(hi));
        return false;
    }
    out = (int)v->asInt();
    return true;
}

bool getBool(const sp::Json& patch, const char* key, bool& out, std::string* error, bool& bad) {
    const sp::Json* v = patch.get(key);
    if (v == nullptr) return false;
    if (!v->isBool()) {
        bad = true;
        fail(error, std::string(key) + " must be true or false");
        return false;
    }
    out = v->asBool();
    return true;
}

bool getText(const sp::Json& patch, const char* key, size_t maxLen, std::string& out, std::string* error, bool& bad) {
    const sp::Json* v = patch.get(key);
    if (v == nullptr) return false;
    if (!v->isString() || v->asString().size() > maxLen) {
        bad = true;
        fail(error, std::string(key) + " must be a text of at most " + std::to_string(maxLen) + " bytes");
        return false;
    }
    out = v->asString();
    return true;
}

}  // namespace

bool Settings::validOutput(const std::string& output) { return output == "speaker" || output == "headphone" || output == "line"; }

bool Settings::apply(const sp::Json& patch, std::string* error) {
    if (!patch.isObject()) return fail(error, "the settings must be an object");
    Settings next = *this;
    bool bad = false;
    std::string t;
    if (getText(patch, "deviceName", 32, t, error, bad)) {
        // a name for the network and the list of servers: letters, digits, space, dash and underscore
        bool ok = !t.empty();
        for (char c : t) ok = ok && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == ' ' || c == '-' || c == '_');
        if (!ok) return fail(error, "deviceName may have letters, digits, space, - and _ and must not be empty");
        next.deviceName = t;
    }
    if (getText(patch, "webPassword", 64, t, error, bad)) next.webPassword = t;
    getBool(patch, "allowUnpaired", next.allowUnpaired, error, bad);
    if (getText(patch, "output", 16, t, error, bad)) {
        if (!validOutput(t)) return fail(error, "output must be speaker, headphone or line");
        next.output = t;
    }
    getInt(patch, "volume", 0, 100, next.volume, error, bad);
    getBool(patch, "muted", next.muted, error, bad);
    getInt(patch, "outputDelayMs", 0, 5000, next.outputDelayMs, error, bad);
    getInt(patch, "gainDb", 0, 9, next.gainDb, error, bad);
    if (bad) return false;
    *this = next;
    return true;
}

sp::Json Settings::toJson(bool secrets) const {
    sp::Json o = sp::Json::object();
    o.set("deviceName", sp::Json::string(deviceName));
    if (secrets) {
        o.set("webPassword", sp::Json::string(webPassword));
    } else {
        o.set("webPasswordSet", sp::Json::boolean(!webPassword.empty()));
    }
    o.set("allowUnpaired", sp::Json::boolean(allowUnpaired));
    o.set("output", sp::Json::string(output));
    o.set("volume", sp::Json::integer(volume));
    o.set("muted", sp::Json::boolean(muted));
    o.set("outputDelayMs", sp::Json::integer(outputDelayMs));
    o.set("gainDb", sp::Json::integer(gainDb));
    return o;
}

}  // namespace spk
