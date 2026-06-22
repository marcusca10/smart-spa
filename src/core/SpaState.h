// SpaState.h — The single source of truth describing the current spa state.
// Produced by SpaController, consumed by the web UI, MQTT and Home Assistant.
#pragma once

#include <Arduino.h>

struct SpaState {
  // Temperatures (always stored in Celsius internally).
  float waterTempC = NAN;
  float heaterTempC = NAN;
  float setpointC = 37.0f;
  bool useFahrenheit = false;

  // Actuator state.
  uint8_t pump1Speed = 0;  // 0=off,1=low,2=high
  uint8_t pump2Speed = 0;  // 0=off,1=on
  bool circulation = false;
  bool ozone = false;
  bool light = false;
  uint8_t lightR = 255, lightG = 255, lightB = 255;

  // Heater / control.
  bool heating = false;          // heater currently energised
  bool heatingEnabled = true;    // master "heat mode" on/off

  // Faults.
  bool sensorFault = false;  // open/short on a sensor
  bool flowFault = false;    // |water-heater| too large => no flow
  bool overTemp = false;     // water above max setpoint

  // Energy estimation.
  double energyWh = 0.0;     // cumulative estimated energy
  uint16_t powerNowW = 0;    // instantaneous estimated power draw

  // Connectivity (filled by network layer for the dashboard).
  bool wifiConnected = false;
  bool mqttConnected = false;
  String ipAddress = "";
};
