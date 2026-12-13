// The state that the tasks share: the settings.
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <string>

#include "speaker_settings.h"

namespace state {

/// A scoped lock of a FreeRTOS mutex.
class Guard {
public:
    explicit Guard(SemaphoreHandle_t m) : m_(m) { xSemaphoreTake(m_, portMAX_DELAY); }
    ~Guard() { xSemaphoreGive(m_); }

private:
    SemaphoreHandle_t m_;
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
};

void init();

spk::Settings settings();
/// Grows with every change: the tasks compare it with the one they applied.
uint32_t settingsVersion();
/// Validates, applies and stores the change. @return false with the reason in err
bool changeSettings(const sp::Json& patch, std::string* err);
void resetSettings();

}  // namespace state
