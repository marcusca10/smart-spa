// Mcp23017Bank.h — Thin wrapper around the Adafruit MCP23X17 driver that
// represents the relay/contactor bank on Port A (via the ULN2803A).
//
// Fail-safe: on begin() every channel is configured as OUTPUT and driven LOW
// (ULN2803A input low => Darlington off => contactor de-energised).
#pragma once

#include <Adafruit_MCP23X17.h>
#include <Arduino.h>

class Mcp23017Bank {
 public:
  bool begin(uint8_t address, TwoWire* wire = &Wire);

  // Set a single output channel (0..15). true => contactor energised.
  void set(uint8_t channel, bool on);
  bool get(uint8_t channel) const;

  // Drive every channel low (all loads off).
  void allOff();

  bool ok() const { return ok_; }

 private:
  Adafruit_MCP23X17 mcp_;
  uint16_t state_ = 0;  // cached output bits
  bool ok_ = false;
};
