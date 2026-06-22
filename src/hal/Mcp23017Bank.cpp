// Mcp23017Bank.cpp
#include "hal/Mcp23017Bank.h"

#include "util/Log.h"

#define TAG "mcp"

bool Mcp23017Bank::begin(uint8_t address, TwoWire* wire) {
  if (!mcp_.begin_I2C(address, wire)) {
    LOGE(TAG, "MCP23017 not found at 0x%02X", address);
    ok_ = false;
    return false;
  }
  // All 16 pins as outputs, driven low (fail-safe: all loads off).
  for (uint8_t i = 0; i < 16; i++) {
    mcp_.pinMode(i, OUTPUT);
    mcp_.digitalWrite(i, LOW);
  }
  state_ = 0;
  ok_ = true;
  LOGI(TAG, "MCP23017 ready at 0x%02X", address);
  return true;
}

void Mcp23017Bank::set(uint8_t channel, bool on) {
  if (channel > 15 || !ok_) return;
  mcp_.digitalWrite(channel, on ? HIGH : LOW);
  if (on) {
    state_ |= (1u << channel);
  } else {
    state_ &= ~(1u << channel);
  }
}

bool Mcp23017Bank::get(uint8_t channel) const {
  if (channel > 15) return false;
  return (state_ >> channel) & 0x1;
}

void Mcp23017Bank::allOff() {
  if (!ok_) return;
  for (uint8_t i = 0; i < 16; i++) {
    mcp_.digitalWrite(i, LOW);
  }
  state_ = 0;
}
