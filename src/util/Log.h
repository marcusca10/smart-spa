// Log.h — Tiny logging helper around the Arduino serial port.
#pragma once

#include <Arduino.h>

#define LOG_PRINTF(tag, fmt, ...) \
  Serial.printf("[%8lu][" tag "] " fmt "\n", millis(), ##__VA_ARGS__)

#define LOGI(tag, fmt, ...) LOG_PRINTF(tag, fmt, ##__VA_ARGS__)
#define LOGW(tag, fmt, ...) LOG_PRINTF(tag, "WARN: " fmt, ##__VA_ARGS__)
#define LOGE(tag, fmt, ...) LOG_PRINTF(tag, "ERROR: " fmt, ##__VA_ARGS__)
