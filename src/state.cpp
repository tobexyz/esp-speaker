#include "state.h"

#include "store.h"

namespace state {

namespace {
SemaphoreHandle_t gSettingsMutex;
spk::Settings gSettings;
uint32_t gVersion = 1;
}  // namespace

void init() {
    gSettingsMutex = xSemaphoreCreateMutex();
    store::loadSettings(gSettings);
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
    store::saveSettings(gSettings);
    return true;
}

void resetSettings() {
    Guard g(gSettingsMutex);
    gSettings = spk::Settings();
    gVersion++;
}

}  // namespace state
