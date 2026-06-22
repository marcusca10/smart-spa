// Config.cpp — Load/save the configuration as JSON on LittleFS.
#include "config/Config.h"

#include <LittleFS.h>

#include "util/Log.h"

#define TAG "config"

static const char* kConfigPath = "/config.json";

Config g_config;

void Config::toJson(JsonObject o) const {
  o["hostname"] = hostname;
  o["timezone"] = timezone;
  o["tzName"] = tzName;
  o["ntpServer"] = ntpServer;
  o["ntpServer2"] = ntpServer2;
  o["ntpServer3"] = ntpServer3;

  o["wifiSsid"] = wifiSsid;
  o["wifiPassword"] = wifiPassword;
  o["apSsid"] = apSsid;
  o["apPassword"] = apPassword;

  o["adminUser"] = adminUser;
  o["adminPassword"] = adminPassword;

  o["mqttEnabled"] = mqttEnabled;
  o["mqttHost"] = mqttHost;
  o["mqttPort"] = mqttPort;
  o["mqttUser"] = mqttUser;
  o["mqttPassword"] = mqttPassword;
  o["mqttBaseTopic"] = mqttBaseTopic;
  o["mqttHeartbeatSec"] = mqttHeartbeatSec;

  o["haDiscovery"] = haDiscovery;
  o["haDiscoveryPrefix"] = haDiscoveryPrefix;

  o["driverId"] = driverId;
  o["displayId"] = displayId;

  o["useFahrenheit"] = useFahrenheit;
  o["setpointC"] = setpointC;
  o["minSetpointC"] = minSetpointC;
  o["maxSetpointC"] = maxSetpointC;
  o["hysteresisC"] = hysteresisC;
  o["flowFaultDeltaC"] = flowFaultDeltaC;

  o["powerHeaterW"] = powerHeaterW;
  o["powerPump1LowW"] = powerPump1LowW;
  o["powerPump1HighW"] = powerPump1HighW;
  o["powerPump2W"] = powerPump2W;
  o["powerCirculationW"] = powerCirculationW;
  o["powerOzoneW"] = powerOzoneW;
  o["powerLightW"] = powerLightW;

  JsonArray arr = o["schedules"].to<JsonArray>();
  for (const auto& s : schedules) {
    JsonObject e = arr.add<JsonObject>();
    e["enabled"] = s.enabled;
    e["startHour"] = s.startHour;
    e["startMinute"] = s.startMinute;
    e["durationMin"] = s.durationMin;
    e["daysMask"] = s.daysMask;
    e["runFiltration"] = s.runFiltration;
    e["allowHeating"] = s.allowHeating;
  }
}

void Config::fromJson(JsonObjectConst o) {
  hostname = o["hostname"] | hostname;
  timezone = o["timezone"] | timezone;
  tzName = o["tzName"] | tzName;
  ntpServer = o["ntpServer"] | ntpServer;
  ntpServer2 = o["ntpServer2"] | ntpServer2;
  ntpServer3 = o["ntpServer3"] | ntpServer3;

  wifiSsid = o["wifiSsid"] | wifiSsid;
  wifiPassword = o["wifiPassword"] | wifiPassword;
  apSsid = o["apSsid"] | apSsid;
  apPassword = o["apPassword"] | apPassword;

  adminUser = o["adminUser"] | adminUser;
  adminPassword = o["adminPassword"] | adminPassword;

  mqttEnabled = o["mqttEnabled"] | mqttEnabled;
  mqttHost = o["mqttHost"] | mqttHost;
  mqttPort = o["mqttPort"] | mqttPort;
  mqttUser = o["mqttUser"] | mqttUser;
  mqttPassword = o["mqttPassword"] | mqttPassword;
  mqttBaseTopic = o["mqttBaseTopic"] | mqttBaseTopic;
  mqttHeartbeatSec = o["mqttHeartbeatSec"] | mqttHeartbeatSec;

  haDiscovery = o["haDiscovery"] | haDiscovery;
  haDiscoveryPrefix = o["haDiscoveryPrefix"] | haDiscoveryPrefix;

  driverId = o["driverId"] | driverId;
  displayId = o["displayId"] | displayId;

  useFahrenheit = o["useFahrenheit"] | useFahrenheit;
  setpointC = o["setpointC"] | setpointC;
  minSetpointC = o["minSetpointC"] | minSetpointC;
  maxSetpointC = o["maxSetpointC"] | maxSetpointC;
  hysteresisC = o["hysteresisC"] | hysteresisC;
  flowFaultDeltaC = o["flowFaultDeltaC"] | flowFaultDeltaC;

  powerHeaterW = o["powerHeaterW"] | powerHeaterW;
  powerPump1LowW = o["powerPump1LowW"] | powerPump1LowW;
  powerPump1HighW = o["powerPump1HighW"] | powerPump1HighW;
  powerPump2W = o["powerPump2W"] | powerPump2W;
  powerCirculationW = o["powerCirculationW"] | powerCirculationW;
  powerOzoneW = o["powerOzoneW"] | powerOzoneW;
  powerLightW = o["powerLightW"] | powerLightW;

  schedules.clear();
  if (o["schedules"].is<JsonArrayConst>()) {
    for (JsonObjectConst e : o["schedules"].as<JsonArrayConst>()) {
      ScheduleEntry s;
      s.enabled = e["enabled"] | false;
      s.startHour = e["startHour"] | 0;
      s.startMinute = e["startMinute"] | 0;
      s.durationMin = e["durationMin"] | 60;
      s.daysMask = e["daysMask"] | 0x7F;
      s.runFiltration = e["runFiltration"] | true;
      s.allowHeating = e["allowHeating"] | true;
      schedules.push_back(s);
    }
  }
}

bool Config::load() {
  if (!LittleFS.exists(kConfigPath)) {
    LOGW(TAG, "no config file, using defaults");
    return false;
  }
  File f = LittleFS.open(kConfigPath, "r");
  if (!f) {
    LOGE(TAG, "failed to open %s", kConfigPath);
    return false;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    LOGE(TAG, "config parse error: %s", err.c_str());
    return false;
  }
  fromJson(doc.as<JsonObjectConst>());
  LOGI(TAG, "config loaded");
  return true;
}

bool Config::save() {
  JsonDocument doc;
  toJson(doc.to<JsonObject>());
  File f = LittleFS.open(kConfigPath, "w");
  if (!f) {
    LOGE(TAG, "failed to open %s for write", kConfigPath);
    return false;
  }
  serializeJsonPretty(doc, f);
  f.close();
  LOGI(TAG, "config saved");
  return true;
}
