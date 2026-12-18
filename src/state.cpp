#include "state.h"

#include "audio_out.h"
#include "store.h"

namespace state {

namespace {
SemaphoreHandle_t gSettingsMutex;
SemaphoreHandle_t gLinkMutex;
Link gLink;
spk::Settings gSettings;
uint32_t gVersion = 1;

// What the audio output follows: the output, the volume and the mute of the settings (the output code is in esp-device-kit and knows no settings).
void publishControls(const spk::Settings& s) {
    audio_out::Controls c;
    c.output = board::outputFromName(s.output.c_str());
    c.volume = s.volume;
    c.muted = s.muted;
    audio_out::setControls(c);
}
}  // namespace

void init() {
    gSettingsMutex = xSemaphoreCreateMutex();
    gLinkMutex = xSemaphoreCreateMutex();
    store::loadSettings(gSettings);
    publishControls(gSettings);
}

spk::Settings settings() {
    Guard g(gSettingsMutex);
    return gSettings;
}

uint32_t settingsVersion() {
    Guard g(gSettingsMutex);
    return gVersion;
}

bool changeSettings(const sp::Json& patch, std::string* err) {
    Guard g(gSettingsMutex);
    spk::Settings next = gSettings;
    if (!next.apply(patch, err)) return false;
    gSettings = next;
    gVersion++;
    publishControls(gSettings);
    store::saveSettings(gSettings);
    return true;
}

void resetSettings() {
    Guard g(gSettingsMutex);
    gSettings = spk::Settings();
    gVersion++;
    publishControls(gSettings);
}

void publishLink(const Link& link) {
    Guard g(gLinkMutex);
    gLink = link;
}

Link link() {
    Guard g(gLinkMutex);
    return gLink;
}

}  // namespace state
