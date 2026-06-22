// main.cpp — Smart-SPA firmware entry point.
//
// Boot sequence:
//   1. Mount LittleFS and load configuration.
//   2. Create the selected spa driver and start the controller (fail-safe:
//      all loads off until explicitly commanded).
//   3. Bring up WiFi (station, with AP + captive-portal fallback).
//   4. Start NTP, OTA, MQTT (+ Home Assistant discovery) and the web UI.
#include <Arduino.h>
#include <LittleFS.h>
#include <time.h>

#include "config/Config.h"
#include "core/SpaController.h"
#include "display/DisplayRegistry.h"
#include "drivers/SpaDriverRegistry.h"
#include "net/MqttService.h"
#include "net/OtaService.h"
#include "net/WebInterface.h"
#include "net/WifiManager.h"
#include "util/Log.h"

#define TAG "main"

static uint32_t s_lastConnUpdate = 0;
static bool s_timeConfigured = false;

static void configureTime() {
  // configTzTime sets the POSIX TZ and starts SNTP against up to 3 servers.
  // NOTE: schedules are stored and evaluated in UTC, so the TZ here only
  // affects any local-time display; it does not move schedule windows.
  const char* s2 = g_config.ntpServer2.isEmpty() ? nullptr
                                                  : g_config.ntpServer2.c_str();
  const char* s3 = g_config.ntpServer3.isEmpty() ? nullptr
                                                  : g_config.ntpServer3.c_str();
  configTzTime(g_config.timezone.c_str(), g_config.ntpServer.c_str(), s2, s3);
  s_timeConfigured = true;
  LOGI(TAG, "NTP configured (%s / %s / %s, TZ=%s)",
       g_config.ntpServer.c_str(),
       g_config.ntpServer2.isEmpty() ? "-" : g_config.ntpServer2.c_str(),
       g_config.ntpServer3.isEmpty() ? "-" : g_config.ntpServer3.c_str(),
       g_config.timezone.c_str());
}

void setup() {
  Serial.begin(115200);
  delay(200);
  LOGI(TAG, "Smart-SPA %s booting", SPA_FW_VERSION);

  // The LittleFS partition is named "littlefs" in partitions.csv; the Arduino
  // default label is "spiffs", so the label must be passed explicitly.
  if (!LittleFS.begin(true, "/littlefs", 10, "littlefs")) {
    LOGE(TAG, "LittleFS mount failed");
  }
  g_config.load();

  // ---- Spa driver + display + controller ----
  SpaDriver* driver = SpaDriverRegistry::create(g_config.driverId);
  if (!driver) {
    LOGE(TAG, "unknown driver '%s', falling back to balboa_gs510sz",
         g_config.driverId.c_str());
    driver = SpaDriverRegistry::create("balboa_gs510sz");
  }

  SpaDisplay* display = DisplayRegistry::create(g_config.displayId);
  if (!display) {
    LOGE(TAG, "unknown display '%s', falling back to none",
         g_config.displayId.c_str());
    display = DisplayRegistry::create("none");
  }

  g_controller.begin(driver, display);

  // Push state changes to MQTT as they happen.
  g_controller.onChange([](const SpaState& st) { g_mqtt.publishState(st); });

  // ---- Networking ----
  g_wifi.begin();
  if (g_wifi.isStationConnected()) {
    configureTime();
  }
  g_ota.begin();
  g_mqtt.begin(&g_controller);
  g_web.begin(&g_controller);

  LOGI(TAG, "boot complete");
}

void loop() {
  g_wifi.loop();
  g_controller.loop();
  g_mqtt.loop();
  g_web.loop();
  g_ota.loop();

  // Configure NTP once the station link comes up.
  if (!s_timeConfigured && g_wifi.isStationConnected()) {
    configureTime();
  }

  // Refresh connectivity info shown on the dashboard (once per second).
  uint32_t now = millis();
  if (now - s_lastConnUpdate > 1000) {
    s_lastConnUpdate = now;
    g_controller.setConnectivity(g_wifi.isStationConnected(),
                                 g_mqtt.connected(), g_wifi.ipAddress());
  }
}
