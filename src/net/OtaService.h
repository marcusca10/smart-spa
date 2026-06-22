// OtaService.h — Network firmware updates via ArduinoOTA (Arduino IDE / PlatformIO
// "Upload Over The Air"). Browser-based upload is handled in WebInterface.
#pragma once

#include <Arduino.h>

class OtaService {
 public:
  void begin();
  void loop();
};

extern OtaService g_ota;
