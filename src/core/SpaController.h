// SpaController.h — Orchestrates the spa: thermostat, safety, schedules,
// energy estimation and panel UI. Model-agnostic: talks only to SpaDriver.
#pragma once

#include <functional>

#include "core/Scheduler.h"
#include "core/SpaState.h"
#include "display/SpaDisplay.h"
#include "drivers/SpaDriver.h"

class SpaController {
 public:
  using ChangeCallback = std::function<void(const SpaState&)>;

  // Takes ownership of driver and display.
  bool begin(SpaDriver* driver, SpaDisplay* display);
  void loop();

  const SpaState& state() const { return state_; }
  const SpaCapabilities& capabilities() const { return driver_->capabilities(); }
  SpaDriver* driver() const { return driver_; }

  // ---- Commands (from web / MQTT / panel) ----
  void setPump1Speed(uint8_t speed);
  void cyclePump1();
  void setPump2(bool on);
  void togglePump2();
  void setLight(bool on);
  void toggleLight();
  void setLightColor(uint8_t r, uint8_t g, uint8_t b);
  void setOzoneManual(bool on);
  void setCirculationManual(bool on);
  void setSetpointC(float c);
  void adjustSetpoint(float deltaC);
  void setUseFahrenheit(bool f);
  void setHeatingEnabled(bool on);
  void toggleHeatingEnabled();
  void resetEnergy();

  // Notified whenever state changes (debounced in loop()).
  void onChange(ChangeCallback cb) { onChange_ = cb; }

  // Allow the network layer to update connectivity fields shown on dashboard.
  void setConnectivity(bool wifi, bool mqtt, const String& ip);

 private:
  void handlePanelButton(SpaButton b);
  void runControl();          // thermostat + safety + schedules
  void updateErrors(bool waterFault, bool heaterFault, bool flowFault,
                    bool overTemp);  // aggregate active error codes
  void updateEnergy();
  void applyOutputs();        // push actuator state to the driver
  void updateDisplay();
  void markChanged() { dirty_ = true; }

  // Asymmetric fault debounce: a fault latches immediately (fail-safe) but only
  // clears after several consecutive fault-free cycles, so noisy/floating
  // sensor inputs don't make the error state flap every control cycle.
  bool debounceFault(bool& latched, uint8_t& clearCount, bool raw);

  SpaDriver* driver_ = nullptr;
  SpaDisplay* display_ = nullptr;
  SpaState state_;
  Scheduler scheduler_;
  ChangeCallback onChange_;

  bool ozoneManual_ = false;
  bool circManual_ = false;

  // Latched fault states + consecutive-clear counters (see debounceFault).
  bool waterFaultLatched_ = false;
  bool heaterFaultLatched_ = false;
  bool flowFaultLatched_ = false;
  bool overTempLatched_ = false;
  uint8_t waterClearCount_ = 0;
  uint8_t heaterClearCount_ = 0;
  uint8_t flowClearCount_ = 0;
  uint8_t overTempClearCount_ = 0;

  uint32_t lastControlMs_ = 0;
  uint32_t lastEnergyMs_ = 0;
  uint32_t lastNotifyMs_ = 0;
  bool dirty_ = true;
};

extern SpaController g_controller;
