// OtaService.cpp
#include "net/OtaService.h"

#include <ArduinoOTA.h>

#include "config/Config.h"
#include "util/Log.h"

#define TAG "ota"

OtaService g_ota;

void OtaService::begin() {
  ArduinoOTA.setHostname(g_config.hostname.c_str());
  if (g_config.adminPassword.length() > 0) {
    ArduinoOTA.setPassword(g_config.adminPassword.c_str());
  }

  ArduinoOTA.onStart([]() { LOGI(TAG, "update start"); });
  ArduinoOTA.onEnd([]() { LOGI(TAG, "update complete"); });
  ArduinoOTA.onError([](ota_error_t error) {
    LOGE(TAG, "update error %u", error);
  });
  ArduinoOTA.begin();
  LOGI(TAG, "ArduinoOTA ready");
}

void OtaService::loop() {
  ArduinoOTA.handle();
}
