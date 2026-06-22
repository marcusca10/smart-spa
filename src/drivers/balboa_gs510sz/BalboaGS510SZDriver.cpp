// BalboaGS510SZDriver.cpp
#include "drivers/balboa_gs510sz/BalboaGS510SZDriver.h"

#include <Wire.h>

#include "config/Pins.h"
#include "util/Log.h"

#define TAG "gs510sz"

bool BalboaGS510SZDriver::begin() {
  // Capabilities for this specific build.
  caps_.model = "Balboa GS510SZ";
  caps_.hasPump1 = true;
  caps_.pump1Speeds = 2;  // Off / Low / High
  caps_.hasPump2 = true;
  caps_.pump2Speeds = 1;  // Off / On
  caps_.hasCirculation = true;
  caps_.hasOzone = true;
  caps_.hasLight = true;
  caps_.lightRgb = false;  // MoodEFX is on/off only; set true for RGB strip
  caps_.hasHeater = true;

  // I2C + relay bank.
  Wire.begin(pins::I2C_SDA, pins::I2C_SCL);
  bool relaysOk = relays_.begin(pins::MCP23017_ADDRESS, &Wire);

  // Temperature sensors (Balboa M7: 30k @ 25C, B=3950, 15k divider).
  waterSensor_.begin(pins::ADC_WATER_TEMP, 15000.0f, 30000.0f, 25.0f, 3860.0f);
  heaterSensor_.begin(pins::ADC_HEATER_TEMP, 15000.0f, 30000.0f, 25.0f, 3860.0f);

  // LED output(s).
  pinMode(pins::LED_R, OUTPUT);
  digitalWrite(pins::LED_R, LOW);
  if (caps_.lightRgb) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    // Core 3.x: pin-based LEDC API.
    ledcAttach(pins::LED_R, 5000, 8);
    ledcAttach(pins::LED_G, 5000, 8);
    ledcAttach(pins::LED_B, 5000, 8);
#else
    // Core 2.x: channel-based LEDC API.
    ledcSetup(kLedcR, 5000, 8);
    ledcSetup(kLedcG, 5000, 8);
    ledcSetup(kLedcB, 5000, 8);
    ledcAttachPin(pins::LED_R, kLedcR);
    ledcAttachPin(pins::LED_G, kLedcG);
    ledcAttachPin(pins::LED_B, kLedcB);
#endif
  }

  // Master contactor (independent safety path). Starts OFF (fail-safe).
  pinMode(pins::MASTER_CONTACTOR, OUTPUT);
  digitalWrite(pins::MASTER_CONTACTOR, LOW);

  LOGI(TAG, "Balboa GS510SZ driver init (relays=%s)",
       relaysOk ? "ok" : "FAIL");
  return relaysOk;
}

void BalboaGS510SZDriver::setPump1(uint8_t speed) {
  // Software interlock mirrors the hardware NC interlock: never both speeds on.
  switch (speed) {
    case 0:
      relays_.set(CH_PUMP1_HIGH, false);
      relays_.set(CH_PUMP1_LOW, false);
      break;
    case 1:  // Low
      relays_.set(CH_PUMP1_HIGH, false);
      relays_.set(CH_PUMP1_LOW, true);
      break;
    default:  // High (>=2)
      relays_.set(CH_PUMP1_LOW, false);
      relays_.set(CH_PUMP1_HIGH, true);
      break;
  }
}

void BalboaGS510SZDriver::setPump2(uint8_t speed) {
  relays_.set(CH_PUMP2, speed > 0);
}

void BalboaGS510SZDriver::setCirculation(bool on) {
  relays_.set(CH_CIRC, on);
}

void BalboaGS510SZDriver::setOzone(bool on) {
  relays_.set(CH_OZONE, on);
}

void BalboaGS510SZDriver::setLight(bool on) {
  if (caps_.lightRgb) {
    // For RGB, "on" defaults to white; setLightColor() overrides.
    uint8_t v = on ? 255 : 0;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(pins::LED_R, v);
    ledcWrite(pins::LED_G, v);
    ledcWrite(pins::LED_B, v);
#else
    ledcWrite(kLedcR, v);
    ledcWrite(kLedcG, v);
    ledcWrite(kLedcB, v);
#endif
  } else {
    digitalWrite(pins::LED_R, on ? HIGH : LOW);
  }
}

void BalboaGS510SZDriver::setLightColor(uint8_t r, uint8_t g, uint8_t b) {
  if (!caps_.lightRgb) return;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(pins::LED_R, r);
  ledcWrite(pins::LED_G, g);
  ledcWrite(pins::LED_B, b);
#else
  ledcWrite(kLedcR, r);
  ledcWrite(kLedcG, g);
  ledcWrite(kLedcB, b);
#endif
}

void BalboaGS510SZDriver::setHeater(const HeaterRequest& req) {
  // CH_HEATER drives Node X. The LM393 hardware cutoff can still pull Node X
  // low independently, so even a stuck "enable" here cannot defeat the 52C
  // hardware limit.
  relays_.set(CH_HEATER, req.enable);
}

void BalboaGS510SZDriver::setMasterPower(bool on) {
  digitalWrite(pins::MASTER_CONTACTOR, on ? HIGH : LOW);
}

float BalboaGS510SZDriver::readWaterTempC() {
  return waterSensor_.readC();
}

float BalboaGS510SZDriver::readHeaterTempC() {
  return heaterSensor_.readC();
}

void BalboaGS510SZDriver::loop() {
  // The power pack has no periodic work; the panel is serviced by SpaDisplay.
}
