// SpaController.cpp
#include "core/SpaController.h"

#include <math.h>

#include "config/Config.h"
#include "core/SpaError.h"
#include "util/Log.h"

#define TAG "ctrl"

namespace {
constexpr uint32_t kControlIntervalMs = 1000;  // thermostat cadence
constexpr uint32_t kNotifyMinIntervalMs = 500; // debounce state notifications
constexpr uint8_t kFaultClearCycles = 5;       // consecutive clean cycles to
                                               // clear a latched fault
}  // namespace

SpaController g_controller;

bool SpaController::begin(SpaDriver* driver, SpaDisplay* display) {
  driver_ = driver;
  display_ = display;
  if (!driver_) return false;

  if (!driver_->begin()) {
    LOGE(TAG, "driver begin() failed");
    // Continue anyway so the web UI is reachable for diagnostics.
  }

  // Initialise state from config.
  state_.setpointC = g_config.setpointC;
  state_.useFahrenheit = g_config.useFahrenheit;
  state_.heatingEnabled = true;

  // Wire up the physical panel/display (if any).
  if (display_) {
    display_->begin();
    display_->setButtonCallback([this](SpaButton b) { handlePanelButton(b); });
  }

  // Energise the master contactor so individual loads can be controlled.
  // (Individual contactors are all confirmed OFF by the driver's fail-safe
  // init before this point.)
  driver_->setMasterPower(true);

  applyOutputs();
  LOGI(TAG, "controller ready, model=%s", driver_->capabilities().model);
  return true;
}

void SpaController::loop() {
  driver_->loop();
  if (display_) display_->loop();

  uint32_t now = millis();
  if (now - lastControlMs_ >= kControlIntervalMs) {
    lastControlMs_ = now;
    runControl();
    updateEnergy();
    updateDisplay();
  }

  if (dirty_ && (now - lastNotifyMs_ >= kNotifyMinIntervalMs)) {
    dirty_ = false;
    lastNotifyMs_ = now;
    if (onChange_) onChange_(state_);
  }
}

// ---------------------------------------------------------------------------
// Control loop: read sensors, detect faults, run thermostat + schedules.
// ---------------------------------------------------------------------------
void SpaController::runControl() {
  float water = driver_->readWaterTempC();
  float heater = driver_->readHeaterTempC();

  bool waterFault = debounceFault(waterFaultLatched_, waterClearCount_,
                                  isnan(water));
  bool heaterFault = debounceFault(heaterFaultLatched_, heaterClearCount_,
                                   isnan(heater));
  bool sensorFault = waterFault || heaterFault;
  state_.waterTempC = water;
  state_.heaterTempC = heater;
  state_.sensorFault = sensorFault;

  // Flow fault: large divergence between the two sensors implies no flow.
  bool flowRaw = false;
  if (!sensorFault) {
    flowRaw = fabsf(water - heater) > g_config.flowFaultDeltaC;
  }
  bool flowFault = debounceFault(flowFaultLatched_, flowClearCount_, flowRaw);
  state_.flowFault = flowFault;

  // Over-temperature guard (software backup to the LM393 hardware cutoff).
  bool overTempRaw = !sensorFault && (water >= g_config.maxSetpointC + 2.0f);
  bool overTemp =
      debounceFault(overTempLatched_, overTempClearCount_, overTempRaw);
  state_.overTemp = overTemp;

  // Aggregate active error codes (most severe first) for panel / MQTT / UI.
  updateErrors(waterFault, heaterFault, flowFault, overTemp);

  // Schedule evaluation.
  ScheduleDecision sched = scheduler_.evaluate();

  // Decide whether the heater may run.
  bool wantHeat = state_.heatingEnabled &&
                  !sensorFault && !flowFault && !overTemp &&
                  sched.heatingAllowed &&
                  !isnan(water) &&
                  (water < state_.setpointC - g_config.hysteresisC);

  // Hysteresis: once heating, keep going until setpoint reached.
  if (state_.heating && !sensorFault && !flowFault && !overTemp &&
      state_.heatingEnabled && sched.heatingAllowed &&
      water < state_.setpointC) {
    wantHeat = true;
  }

  // Heater requires water flow: ensure circulation runs while heating.
  bool needCirc = wantHeat || sched.filtrationRequested || circManual_;

  // Apply heater + circulation.
  if (state_.heating != wantHeat) {
    state_.heating = wantHeat;
    markChanged();
  }
  if (state_.circulation != needCirc) {
    state_.circulation = needCirc;
    markChanged();
  }
  // Ozone runs with filtration (or manual).
  bool wantOzone = sched.filtrationRequested || ozoneManual_;
  if (state_.ozone != wantOzone) {
    state_.ozone = wantOzone;
    markChanged();
  }

  HeaterRequest hr;
  hr.enable = wantHeat;
  driver_->setHeater(hr);
  driver_->setCirculation(needCirc);
  driver_->setOzone(wantOzone);
}

// Asymmetric fault debounce: latch a fault the instant it appears (so the
// heater is inhibited immediately) but only clear it after kFaultClearCycles
// consecutive fault-free cycles, suppressing flapping from noisy sensors.
bool SpaController::debounceFault(bool& latched, uint8_t& clearCount,
                                 bool raw) {
  if (raw) {
    latched = true;
    clearCount = 0;
  } else if (latched) {
    if (++clearCount >= kFaultClearCycles) {
      latched = false;
      clearCount = 0;
    }
  }
  return latched;
}

// Build the list of active error codes (see core/SpaError.h), ordered most
// severe first; errorCodes[0] is the code shown on the physical panel.
void SpaController::updateErrors(bool waterFault, bool heaterFault,
                                bool flowFault, bool overTemp) {
  uint8_t codes[SpaState::kMaxErrors];
  uint8_t n = 0;
  auto add = [&](SpaErrorCode c) {
    if (n < SpaState::kMaxErrors) codes[n++] = (uint8_t)c;
  };
  if (overTemp) add(SpaErrorCode::OverTemperature);
  if (flowFault) add(SpaErrorCode::NoFlow);
  if (waterFault) add(SpaErrorCode::WaterSensorFault);
  if (heaterFault) add(SpaErrorCode::HeaterSensorFault);

  bool changed = (n != state_.errorCount);
  for (uint8_t i = 0; i < n && !changed; i++) {
    if (state_.errorCodes[i] != codes[i]) changed = true;
  }
  if (!changed) return;

  state_.errorCount = n;
  for (uint8_t i = 0; i < SpaState::kMaxErrors; i++) {
    state_.errorCodes[i] = (i < n) ? codes[i] : 0;
  }

  // Log only on transitions (not every control cycle) to keep the log clean.
  if (n == 0) {
    LOGI(TAG, "all errors cleared");
  } else {
    for (uint8_t i = 0; i < n; i++) {
      LOGW(TAG, "error E%02u active: %s", codes[i], spaErrorTitle(codes[i]));
    }
  }

  markChanged();
}

void SpaController::updateEnergy() {
  uint32_t now = millis();
  uint32_t dtMs = now - lastEnergyMs_;
  lastEnergyMs_ = now;
  if (dtMs == 0 || dtMs > 60000) return;  // skip first/huge gaps

  uint32_t w = 0;
  if (state_.heating) w += g_config.powerHeaterW;
  if (state_.pump1Speed == 1) w += g_config.powerPump1LowW;
  else if (state_.pump1Speed >= 2) w += g_config.powerPump1HighW;
  if (state_.pump2Speed > 0) w += g_config.powerPump2W;
  if (state_.circulation) w += g_config.powerCirculationW;
  if (state_.ozone) w += g_config.powerOzoneW;
  if (state_.light) w += g_config.powerLightW;

  state_.powerNowW = w;
  state_.energyWh += (double)w * (dtMs / 3600000.0);  // W * hours
}

void SpaController::applyOutputs() {
  driver_->setPump1(state_.pump1Speed);
  driver_->setPump2(state_.pump2Speed);
  driver_->setLight(state_.light);
  if (driver_->capabilities().lightRgb) {
    driver_->setLightColor(state_.lightR, state_.lightG, state_.lightB);
  }
}

void SpaController::updateDisplay() {
  if (!display_) return;
  PanelDisplayState ps;
  ps.temperatureC = isnan(state_.waterTempC) ? 0.0f : state_.waterTempC;
  ps.useFahrenheit = state_.useFahrenheit;
  ps.heating = state_.heating;
  ps.pump1On = state_.pump1Speed > 0;
  ps.pump2On = state_.pump2Speed > 0;
  ps.lightOn = state_.light;
  ps.fault = state_.sensorFault || state_.flowFault || state_.overTemp;
  ps.errorCode = state_.errorCount > 0 ? state_.errorCodes[0] : 0;
  display_->update(ps);
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------
void SpaController::setPump1Speed(uint8_t speed) {
  uint8_t maxSpeed = driver_->capabilities().pump1Speeds;
  if (speed > maxSpeed) speed = maxSpeed;
  state_.pump1Speed = speed;
  driver_->setPump1(speed);
  markChanged();
}

void SpaController::cyclePump1() {
  uint8_t maxSpeed = driver_->capabilities().pump1Speeds;
  uint8_t next = state_.pump1Speed + 1;
  if (next > maxSpeed) next = 0;
  setPump1Speed(next);
}

void SpaController::setPump2(bool on) {
  state_.pump2Speed = on ? 1 : 0;
  driver_->setPump2(state_.pump2Speed);
  markChanged();
}

void SpaController::togglePump2() { setPump2(state_.pump2Speed == 0); }

void SpaController::setLight(bool on) {
  state_.light = on;
  driver_->setLight(on);
  markChanged();
}

void SpaController::toggleLight() { setLight(!state_.light); }

void SpaController::setLightColor(uint8_t r, uint8_t g, uint8_t b) {
  state_.lightR = r;
  state_.lightG = g;
  state_.lightB = b;
  if (driver_->capabilities().lightRgb) {
    driver_->setLightColor(r, g, b);
  }
  markChanged();
}

void SpaController::setOzoneManual(bool on) {
  ozoneManual_ = on;
  markChanged();
}

void SpaController::setCirculationManual(bool on) {
  circManual_ = on;
  markChanged();
}

void SpaController::setSetpointC(float c) {
  if (c < g_config.minSetpointC) c = g_config.minSetpointC;
  if (c > g_config.maxSetpointC) c = g_config.maxSetpointC;
  state_.setpointC = c;
  g_config.setpointC = c;
  markChanged();
}

void SpaController::adjustSetpoint(float deltaC) {
  setSetpointC(state_.setpointC + deltaC);
}

void SpaController::setUseFahrenheit(bool f) {
  state_.useFahrenheit = f;
  g_config.useFahrenheit = f;
  markChanged();
}

void SpaController::setHeatingEnabled(bool on) {
  state_.heatingEnabled = on;
  markChanged();
}

void SpaController::toggleHeatingEnabled() {
  setHeatingEnabled(!state_.heatingEnabled);
}

void SpaController::resetEnergy() {
  state_.energyWh = 0;
  markChanged();
}

void SpaController::setConnectivity(bool wifi, bool mqtt, const String& ip) {
  state_.wifiConnected = wifi;
  state_.mqttConnected = mqtt;
  state_.ipAddress = ip;
}

// ---------------------------------------------------------------------------
// Physical panel button handling
// ---------------------------------------------------------------------------
void SpaController::handlePanelButton(SpaButton b) {
  switch (b) {
    case SpaButton::TempUp:   adjustSetpoint(+0.5f); break;
    case SpaButton::TempDown: adjustSetpoint(-0.5f); break;
    case SpaButton::Pump1:    cyclePump1(); break;
    case SpaButton::Pump2:    togglePump2(); break;
    case SpaButton::Light:    toggleLight(); break;
    case SpaButton::Mode:     toggleHeatingEnabled(); break;
    default: break;
  }
}
