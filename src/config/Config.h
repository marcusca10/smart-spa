// Config.h — Persistent configuration model, stored as JSON on LittleFS.
//
// Everything the user can change from the web UI lives here: WiFi credentials,
// MQTT broker, Home Assistant options, the selected spa driver, temperature
// units/limits, schedules and per-load power ratings (for energy estimation).
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>

// A single scheduled action (filtration or heating window).
// Times are stored in UTC (startHour/startMinute and daysMask refer to UTC).
// The web UI converts to/from the configured local timezone for display.
struct ScheduleEntry {
  bool enabled = false;
  uint8_t startHour = 0;     // 0..23 (UTC)
  uint8_t startMinute = 0;   // 0..59 (UTC)
  uint16_t durationMin = 60; // minutes
  uint8_t daysMask = 0x7F;   // bit0=Sun ... bit6=Sat (UTC day-of-week)
  // What this window controls:
  bool runFiltration = true; // circulation pump + ozone
  bool allowHeating = true;  // permit the heater to reach setpoint
};

struct Config {
  // ---- Identity ----
  String hostname = "smart-spa";

  // ---- Time ----
  // POSIX TZ string used by the firmware (e.g. "CET-1CEST,M3.5.0,M10.5.0/3").
  String timezone = "UTC0";
  // IANA name (e.g. "Europe/Zurich") — used only by the web UI for the
  // timezone dropdown and for converting schedules between local time and UTC.
  String tzName = "Etc/UTC";
  // Up to three NTP servers (2nd/3rd may be empty).
  String ntpServer = "pool.ntp.org";
  String ntpServer2 = "time.google.com";
  String ntpServer3 = "time.cloudflare.com";

  // ---- WiFi (station) ----
  String wifiSsid = "";
  String wifiPassword = "";

  // ---- Access-point fallback (used when station connect fails) ----
  String apSsid = "Smart-SPA-Setup";
  String apPassword = "spa12345";  // >= 8 chars for WPA2

  // ---- Web UI auth (optional) ----
  String adminUser = "admin";
  String adminPassword = "";  // empty = no auth

  // ---- MQTT ----
  bool mqttEnabled = false;
  String mqttHost = "";
  uint16_t mqttPort = 1883;
  String mqttUser = "";
  String mqttPassword = "";
  String mqttBaseTopic = "smartspa";
  // Generic-state heartbeat republish interval (seconds). 0 disables it.
  uint16_t mqttHeartbeatSec = 30;

  // ---- Home Assistant discovery ----
  bool haDiscovery = true;
  String haDiscoveryPrefix = "homeassistant";

  // ---- Spa driver + display selection ----
  String driverId = "balboa_gs510sz";
  String displayId = "vl700s";

  // ---- Temperature ----
  bool useFahrenheit = false;
  float setpointC = 37.0f;
  float minSetpointC = 15.0f;
  float maxSetpointC = 40.0f;
  float hysteresisC = 0.5f;       // thermostat deadband
  float flowFaultDeltaC = 5.0f;   // |water-heater| above this => no-flow fault

  // ---- Energy estimation (watts per load) ----
  uint16_t powerHeaterW = 3000;
  uint16_t powerPump1LowW = 1100;
  uint16_t powerPump1HighW = 2200;
  uint16_t powerPump2W = 1100;
  uint16_t powerCirculationW = 300;
  uint16_t powerOzoneW = 150;
  uint16_t powerLightW = 12;

  // ---- Schedules ----
  std::vector<ScheduleEntry> schedules;

  // ---- Persistence ----
  bool load();   // read /config.json from LittleFS
  bool save();   // write /config.json to LittleFS
  void toJson(JsonObject obj) const;
  void fromJson(JsonObjectConst obj);
};

// Global configuration instance.
extern Config g_config;
