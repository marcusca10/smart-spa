// Pins.h — Central GPIO / hardware pin map for the Smart-SPA controller.
//
// Values taken directly from the hardware design document
// ("Custom Spa Controller — Replacing Balboa GS510SZ / VL700S panel").
//
// NOTE: These are *board-level* pins, shared by every spa driver. The mapping
// of MCP23017 channels to specific loads is model-specific and lives in the
// driver (see drivers/balboa_gs510sz/). The PANEL_* pins are consumed by the
// selected display (see display/).
#pragma once

#include <Arduino.h>

namespace pins {

// ---- I2C bus (MCP23017 I/O expander) ----
constexpr uint8_t I2C_SDA = 21;
constexpr uint8_t I2C_SCL = 22;
constexpr uint8_t MCP23017_ADDRESS = 0x20;  // A0/A1/A2 tied to GND

// ---- Temperature sensors (NTC voltage dividers, ADC1) ----
constexpr uint8_t ADC_WATER_TEMP = 34;   // Sensor A — water temperature
constexpr uint8_t ADC_HEATER_TEMP = 35;  // Sensor B — heater high-limit

// ---- VL700S control panel (through 4-channel level shifter, 3.3V <-> 5V) ----
constexpr uint8_t PANEL_CLOCK = 16;        // ESP32 -> panel (output)
constexpr uint8_t PANEL_DISPLAY_DATA = 17; // ESP32 -> panel (output)
constexpr uint8_t PANEL_BUTTON_DATA = 4;   // panel -> ESP32 (input, IRQ capable)

// ---- LED light (MoodEFX on/off, or RGB upgrade path) ----
constexpr uint8_t LED_R = 25;  // MoodEFX on/off, or Red channel
constexpr uint8_t LED_G = 26;  // Green channel (RGB option B only)
constexpr uint8_t LED_B = 27;  // Blue channel  (RGB option B only)

// ---- Master contactor (independent safety path, IRLZ44N + E-Stop in series) ----
constexpr uint8_t MASTER_CONTACTOR = 32;

}  // namespace pins
