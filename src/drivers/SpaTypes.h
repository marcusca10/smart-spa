// SpaTypes.h — Shared data types used across drivers, controller and network.
#pragma once

#include <Arduino.h>
#include <functional>

// ---------------------------------------------------------------------------
// Logical devices a spa may expose. Drivers advertise which ones they support
// via SpaCapabilities so the UI / MQTT / HA layers can adapt automatically.
// ---------------------------------------------------------------------------
enum class SpaButton : uint8_t {
  None = 0,
  TempUp,
  TempDown,
  Pump1,
  Pump2,
  Pump3,   // blower (not fitted on this build, kept for protocol completeness)
  Light,
  Mode,
};

// Capabilities advertised by a driver. Adding a new spa model only requires a
// new driver that fills this in correctly — the rest of the firmware adapts.
struct SpaCapabilities {
  const char* model = "generic";

  bool hasPump1 = false;
  uint8_t pump1Speeds = 0;  // e.g. 2 = Off/Low/High

  bool hasPump2 = false;
  uint8_t pump2Speeds = 0;  // e.g. 1 = Off/On

  bool hasCirculation = false;
  bool hasOzone = false;

  bool hasLight = false;
  bool lightRgb = false;  // true => setLightColor() is meaningful

  bool hasHeater = false;
};

// Snapshot of the heater-related request the controller passes to the driver.
// The driver maps it to hardware; final enable is still gated by the LM393
// hardware cutoff (Node X) regardless of what we ask for.
struct HeaterRequest {
  bool enable = false;
};

// Display contents the controller wants shown on the physical panel. Consumed
// by a SpaDisplay (see src/display/), which is selected independently of the
// spa driver.
struct PanelDisplayState {
  float temperatureC = 0.0f;
  bool useFahrenheit = false;
  bool heating = false;
  bool pump1On = false;
  bool pump2On = false;
  bool lightOn = false;
  bool fault = false;
  uint8_t errorCode = 0;  // 0 = none; otherwise show "E<code>" on the panel
  bool blink = false;  // e.g. while editing the setpoint
};

// Callback fired by a SpaDisplay when a panel button is pressed.
using PanelButtonCallback = std::function<void(SpaButton)>;
