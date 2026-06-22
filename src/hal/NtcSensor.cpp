// NtcSensor.cpp
#include "hal/NtcSensor.h"

#include <math.h>

namespace {
constexpr float kVref = 3.3f;
constexpr int kSamples = 16;
// Plausible junction voltages. Outside this band => open/short => fault.
constexpr float kMinValidV = 0.20f;
constexpr float kMaxValidV = 3.10f;
}  // namespace

void NtcSensor::begin(uint8_t adcPin, float seriesR, float nominalR,
                      float nominalTc, float beta) {
  pin_ = adcPin;
  seriesR_ = seriesR;
  nominalR_ = nominalR;
  nominalTk_ = nominalTc + 273.15f;
  beta_ = beta;
  analogReadResolution(12);              // 0..4095
  analogSetPinAttenuation(pin_, ADC_11db);  // full ~0..3.3V range
}

float NtcSensor::readC() {
  uint32_t acc = 0;
  for (int i = 0; i < kSamples; i++) {
    acc += analogRead(pin_);
  }
  float counts = acc / float(kSamples);
  float v = (counts / 4095.0f) * kVref;
  lastVoltage_ = v;

  // Fault detection (open or shorted sensor wire).
  if (v < kMinValidV || v > kMaxValidV) {
    return NAN;
  }

  // Divider: junction = 3.3V * Rseries / (Rntc + Rseries)
  //  => Rntc = Rseries * (Vref - V) / V
  float rNtc = seriesR_ * (kVref - v) / v;
  if (rNtc <= 0.0f) {
    return NAN;
  }

  // Beta equation.
  float tInvK = (1.0f / nominalTk_) + (1.0f / beta_) * logf(rNtc / nominalR_);
  float tK = 1.0f / tInvK;
  float tC = tK - 273.15f;

  // Final sanity clamp.
  if (tC < -20.0f || tC > 90.0f) {
    return NAN;
  }
  return tC;
}
