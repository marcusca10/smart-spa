// BalboaGS510SZDriver.h — SpaDriver for the Balboa GS510SZ power pack.
//
// Maps the logical spa devices onto this build's specific hardware:
//   * MCP23017 Port A -> ULN2803A -> 12V contactors (see channel table below).
//   * Two Balboa M7 NTC sensors on ADC1.
//   * MoodEFX LED on a MOSFET (on/off; RGB upgrade path supported).
//   * Master contactor on a dedicated GPIO.
//
// The physical control panel is handled separately by a SpaDisplay (see
// src/display/), selected independently via config.displayId.
#pragma once

#include "drivers/SpaDriver.h"
#include "hal/Mcp23017Bank.h"
#include "hal/NtcSensor.h"

class BalboaGS510SZDriver : public SpaDriver {
 public:
  // MCP23017 Port A channel allocation (hardware doc, section 3.5).
  enum Channel : uint8_t {
    CH_PUMP1_LOW = 0,   // GPA0
    CH_PUMP1_HIGH = 1,  // GPA1  (HW interlocked against CH_PUMP1_LOW)
    CH_PUMP2 = 2,       // GPA2
    CH_HEATER = 3,      // GPA3  (gated by LM393 via Node X)
    CH_OZONE = 4,       // GPA4
    CH_CIRC = 5,        // GPA5
    // GPA6 (CH6) spare
  };

  const char* id() const override { return "balboa_gs510sz"; }
  bool begin() override;
  const SpaCapabilities& capabilities() const override { return caps_; }

  void setPump1(uint8_t speed) override;
  void setPump2(uint8_t speed) override;
  void setCirculation(bool on) override;
  void setOzone(bool on) override;
  void setLight(bool on) override;
  void setLightColor(uint8_t r, uint8_t g, uint8_t b) override;
  void setHeater(const HeaterRequest& req) override;
  void setMasterPower(bool on) override;

  float readWaterTempC() override;
  float readHeaterTempC() override;

  void loop() override;

 private:
  SpaCapabilities caps_;
  Mcp23017Bank relays_;
  NtcSensor waterSensor_;
  NtcSensor heaterSensor_;

  // LEDC PWM channels for the RGB upgrade path.
  static constexpr uint8_t kLedcR = 0;
  static constexpr uint8_t kLedcG = 1;
  static constexpr uint8_t kLedcB = 2;
};
