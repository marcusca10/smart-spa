// WebInterface.h — Async HTTP server: serves the dashboard/config UI from
// LittleFS, exposes a REST API for status + commands + config, handles the
// captive portal, and provides browser-based OTA firmware upload.
#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

#include "core/SpaController.h"

class WebInterface {
 public:
  void begin(SpaController* controller);
  void loop();

 private:
  void setupRoutes();
  bool authOk(AsyncWebServerRequest* request);
  String buildStatusJson();

  AsyncWebServer server_{80};
  SpaController* controller_ = nullptr;
};

extern WebInterface g_web;
