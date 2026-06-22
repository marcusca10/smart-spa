// WebInterface.cpp
#include "net/WebInterface.h"

#include <ArduinoJson.h>
#include <AsyncJson.h>
#include <ElegantOTA.h>
#include <LittleFS.h>
#include <WiFi.h>

#include "config/Config.h"
#include "core/SpaError.h"
#include "drivers/SpaDriverRegistry.h"
#include "display/DisplayRegistry.h"
#include "util/Log.h"

#define TAG "web"

WebInterface g_web;

void WebInterface::begin(SpaController* controller) {
  controller_ = controller;
  setupRoutes();
  // Browser OTA (firmware + filesystem) served at /update by ElegantOTA.
  ElegantOTA.begin(&server_, g_config.adminUser.c_str(),
                   g_config.adminPassword.c_str());
  server_.begin();
  LOGI(TAG, "HTTP server started");
}

void WebInterface::loop() {
  ElegantOTA.loop();
}

bool WebInterface::authOk(AsyncWebServerRequest* request) {
  if (g_config.adminPassword.isEmpty()) return true;
  if (!request->authenticate(g_config.adminUser.c_str(),
                             g_config.adminPassword.c_str())) {
    request->requestAuthentication();
    return false;
  }
  return true;
}

String WebInterface::buildStatusJson() {
  const SpaState& st = controller_->state();
  const SpaCapabilities& caps = controller_->capabilities();

  JsonDocument doc;
  doc["model"] = caps.model;
  doc["fwVersion"] = SPA_FW_VERSION;

  JsonObject temp = doc["temp"].to<JsonObject>();
  if (!isnan(st.waterTempC)) temp["waterC"] = serialized(String(st.waterTempC, 1));
  if (!isnan(st.heaterTempC)) temp["heaterC"] = serialized(String(st.heaterTempC, 1));
  temp["setpointC"] = serialized(String(st.setpointC, 1));
  temp["useFahrenheit"] = st.useFahrenheit;
  temp["minC"] = g_config.minSetpointC;
  temp["maxC"] = g_config.maxSetpointC;

  doc["pump1Speed"] = st.pump1Speed;
  doc["pump1Speeds"] = caps.pump1Speeds;
  doc["pump2"] = st.pump2Speed > 0;
  doc["hasPump2"] = caps.hasPump2;
  doc["circulation"] = st.circulation;
  doc["ozone"] = st.ozone;
  doc["hasOzone"] = caps.hasOzone;
  doc["light"] = st.light;
  doc["lightRgb"] = caps.lightRgb;
  doc["heating"] = st.heating;
  doc["heatingEnabled"] = st.heatingEnabled;

  doc["sensorFault"] = st.sensorFault;
  doc["flowFault"] = st.flowFault;
  doc["overTemp"] = st.overTemp;

  // Active error codes (see core/SpaError.h), most severe first. The titles
  // are sent so the UI stays in sync with the firmware error table.
  JsonArray errs = doc["errors"].to<JsonArray>();
  for (uint8_t i = 0; i < st.errorCount; i++) {
    JsonObject e = errs.add<JsonObject>();
    e["code"] = st.errorCodes[i];
    e["title"] = spaErrorTitle(st.errorCodes[i]);
  }

  doc["powerW"] = st.powerNowW;
  doc["energyKwh"] = serialized(String(st.energyWh / 1000.0, 3));

  doc["wifi"] = st.wifiConnected;
  doc["mqtt"] = st.mqttConnected;
  doc["ip"] = st.ipAddress;

  String out;
  serializeJson(doc, out);
  return out;
}

void WebInterface::setupRoutes() {
  // ---- Status ----
  server_.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!authOk(req)) return;
    req->send(200, "application/json", buildStatusJson());
  });

  // ---- Commands (query parameters) ----
  server_.on("/api/command", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!authOk(req)) return;
    auto P = [&](const char* k) -> String {
      return req->hasParam(k, true) ? req->getParam(k, true)->value()
             : req->hasParam(k)     ? req->getParam(k)->value()
                                    : String();
    };

    if (req->hasParam("setpoint", true) || req->hasParam("setpoint"))
      controller_->setSetpointC(P("setpoint").toFloat());
    if (req->hasParam("pump1", true) || req->hasParam("pump1"))
      controller_->setPump1Speed((uint8_t)P("pump1").toInt());
    if (req->hasParam("pump2", true) || req->hasParam("pump2"))
      controller_->setPump2(P("pump2") == "1" || P("pump2") == "true");
    if (req->hasParam("light", true) || req->hasParam("light"))
      controller_->setLight(P("light") == "1" || P("light") == "true");
    if (req->hasParam("heat", true) || req->hasParam("heat"))
      controller_->setHeatingEnabled(P("heat") == "1" || P("heat") == "true");
    if (req->hasParam("ozone", true) || req->hasParam("ozone"))
      controller_->setOzoneManual(P("ozone") == "1" || P("ozone") == "true");
    if (req->hasParam("circulation", true) || req->hasParam("circulation"))
      controller_->setCirculationManual(P("circulation") == "1" ||
                                        P("circulation") == "true");
    if (req->hasParam("unit", true) || req->hasParam("unit"))
      controller_->setUseFahrenheit(P("unit") == "F" || P("unit") == "f");
    if (req->hasParam("resetEnergy", true) || req->hasParam("resetEnergy"))
      controller_->resetEnergy();
    if (req->hasParam("rgb", true) || req->hasParam("rgb")) {
      int r = 0, g = 0, b = 0;
      if (sscanf(P("rgb").c_str(), "%d,%d,%d", &r, &g, &b) == 3)
        controller_->setLightColor(r, g, b);
    }

    req->send(200, "application/json", buildStatusJson());
  });

  // ---- Read config ----
  server_.on("/api/config", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!authOk(req)) return;
    JsonDocument doc;
    g_config.toJson(doc.to<JsonObject>());
    // Never expose secrets back to the browser.
    doc["wifiPassword"] = "";
    doc["apPassword"] = "";
    doc["mqttPassword"] = "";
    doc["adminPassword"] = "";
    JsonArray drv = doc["availableDrivers"].to<JsonArray>();
    for (const auto& id : SpaDriverRegistry::available()) drv.add(id);
    JsonArray dsp = doc["availableDisplays"].to<JsonArray>();
    for (const auto& id : DisplayRegistry::available()) dsp.add(id);
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  // ---- Save config (JSON body) ----
  auto* cfgHandler = new AsyncCallbackJsonWebHandler(
      "/api/config", [this](AsyncWebServerRequest* req, JsonVariant& json) {
        if (!authOk(req)) return;
        JsonObjectConst o = json.as<JsonObjectConst>();
        // Preserve existing secrets when the browser sends them empty
        // (the UI never echoes stored passwords back).
        String oldWifi = g_config.wifiPassword;
        String oldAp = g_config.apPassword;
        String oldMqtt = g_config.mqttPassword;
        String oldAdmin = g_config.adminPassword;

        g_config.fromJson(o);

        auto restoreIfEmpty = [](String& current, const String& previous) {
          if (current.isEmpty()) current = previous;
        };
        restoreIfEmpty(g_config.wifiPassword, oldWifi);
        restoreIfEmpty(g_config.apPassword, oldAp);
        restoreIfEmpty(g_config.mqttPassword, oldMqtt);
        restoreIfEmpty(g_config.adminPassword, oldAdmin);

        g_config.save();
        req->send(200, "application/json",
                  "{\"ok\":true,\"reboot\":true}");
        // Reboot on the device side so applying the new config never depends
        // on the browser sending a second /api/reboot request (which it only
        // does after a blocking confirm dialog, and can be lost on AP switch).
        delay(200);
        ESP.restart();
      });
  server_.addHandler(cfgHandler);

  // ---- Reboot ----
  server_.on("/api/reboot", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!authOk(req)) return;
    req->send(200, "application/json", "{\"ok\":true}");
    delay(200);
    ESP.restart();
  });

  // ---- Factory reset (erase saved config, reboot to defaults) ----
  server_.on("/api/factory-reset", HTTP_POST,
             [this](AsyncWebServerRequest* req) {
    if (!authOk(req)) return;
    LittleFS.remove("/config.json");
    LOGW(TAG, "factory reset requested; rebooting to defaults");
    req->send(200, "application/json", "{\"ok\":true}");
    delay(200);
    ESP.restart();
  });

  // ---- WiFi scan (populates the SSID picker in the UI) ----
  // First GET kicks off an async scan and returns {"scanning":true}; the UI
  // polls until the network list is ready. Async keeps the web server
  // responsive (a blocking scan would stall the AsyncTCP task).
  server_.on("/api/wifi/scan", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!authOk(req)) return;
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_FAILED) {
      WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false);
      n = WIFI_SCAN_RUNNING;
    }
    JsonDocument doc;
    if (n == WIFI_SCAN_RUNNING) {
      doc["scanning"] = true;
    } else {
      doc["scanning"] = false;
      JsonArray nets = doc["networks"].to<JsonArray>();
      for (int i = 0; i < n; i++) {
        String ssid = WiFi.SSID(i);
        if (ssid.isEmpty()) continue;
        bool dup = false;
        for (JsonObject e : nets) {
          if (ssid == e["ssid"].as<const char*>()) { dup = true; break; }
        }
        if (dup) continue;
        JsonObject e = nets.add<JsonObject>();
        e["ssid"] = ssid;
        e["rssi"] = WiFi.RSSI(i);
        e["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
      }
      WiFi.scanDelete();
    }
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  // ---- Static web UI from LittleFS ----
  auto& staticHandler =
      server_.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  if (!g_config.adminPassword.isEmpty()) {
    staticHandler.setAuthentication(g_config.adminUser.c_str(),
                                    g_config.adminPassword.c_str());
  }

  // ---- Captive portal: redirect unknown hosts to the dashboard ----
  server_.onNotFound([](AsyncWebServerRequest* req) {
    if (LittleFS.exists("/index.html")) {
      req->redirect("/");
    } else {
      req->send(200, "text/html",
                "<h1>Smart-SPA</h1><p>Web UI not uploaded. Run "
                "<code>pio run -t uploadfs</code>.</p>");
    }
  });
}
