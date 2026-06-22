// NullDisplay.h — A no-op display for headless operation (no physical panel).
//
// Selected via config.displayId = "none". The spa is then controlled purely
// through the web UI / MQTT. All methods are safe no-ops.
#pragma once

#include "display/SpaDisplay.h"

class NullDisplay : public SpaDisplay {
 public:
  const char* id() const override { return "none"; }
  bool begin() override { return true; }
  void setButtonCallback(PanelButtonCallback) override {}
  void update(const PanelDisplayState&) override {}
  void loop() override {}
};
