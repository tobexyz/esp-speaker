#include "event_log.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <stdarg.h>

namespace event_log {

namespace {
const int kLines = 40;
const int kLen = 120;
char gBuf[kLines][kLen];
uint32_t gCount = 0;
SemaphoreHandle_t gMutex = nullptr;
}  // namespace

void begin() { gMutex = xSemaphoreCreateMutex(); }

void add(const char* format, ...) {
    char text[kLen - 14];
    va_list ap;
    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    uint32_t ms = millis();
    char line[kLen];
    snprintf(line, sizeof(line), "[%lu.%01lu s] %s", (unsigned long)(ms / 1000), (unsigned long)((ms % 1000) / 100), text);
    Serial.println(line);
    if (gMutex == nullptr) return;
    xSemaphoreTake(gMutex, portMAX_DELAY);
    strlcpy(gBuf[gCount % kLines], line, kLen);
    gCount++;
    xSemaphoreGive(gMutex);
}

std::vector<std::string> lines() {
    std::vector<std::string> out;
    if (gMutex == nullptr) return out;
    xSemaphoreTake(gMutex, portMAX_DELAY);
    uint32_t first = gCount > (uint32_t)kLines ? gCount - kLines : 0;
    for (uint32_t i = first; i < gCount; i++) out.push_back(gBuf[i % kLines]);
    xSemaphoreGive(gMutex);
    return out;
}

}  // namespace event_log
