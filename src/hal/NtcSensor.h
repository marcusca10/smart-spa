// NtcSensor.h — Reads a Balboa M7 NTC thermistor on an ESP32 ADC pin.
//
// Circuit (from hardware doc):
//   3.3V -> NTC -> junction -> 15k fixed -> GND, with 100nF filter.
//   The junction feeds an ADC1 input. As temperature rises, NTC resistance
//   falls, so the junction voltage rises.
//
// The thermistor is modelled with the Beta equation:
//   1/T = 1/T0 + (1/B) * ln(R/R0)
//
// Open/short detection: a wire-open reads ~0 V, a short reads ~3.3 V. Both map
// to implausible temperatures and are reported as NAN.
#pragma once

#include <Arduino.h>

class NtcSensor {
 public:
  // adcPin:   ESP32 ADC1 GPIO (34/35/...).
  // seriesR:  fixed divider resistor in ohms (15000).
  // nominalR: NTC resistance at nominalT (30000 @ 25C).
  // beta:     thermistor Beta constant (~3860, fitted to the measured Balboa
  //           sensor chart in docs/ over the 25-40C operating band:
  //           30000 ohm @ 25C, ~16140 ohm @ 40C).
  void begin(uint8_t adcPin, float seriesR = 15000.0f,
             float nominalR = 30000.0f, float nominalTc = 25.0f,
             float beta = 3860.0f);

  // Returns temperature in Celsius, or NAN on sensor fault.
  float readC();

  // Raw averaged voltage at the divider junction (for diagnostics).
  float lastVoltage() const { return lastVoltage_; }

 private:
  uint8_t pin_ = 0;
  float seriesR_ = 15000.0f;
  float nominalR_ = 30000.0f;
  float nominalTk_ = 298.15f;  // 25C in Kelvin
  float beta_ = 3860.0f;
  float lastVoltage_ = 0.0f;
};
