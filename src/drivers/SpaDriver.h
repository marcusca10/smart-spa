// SpaDriver.h — Abstract interface every spa-model driver must implement.
//
// A "driver" isolates all model-specific hardware behaviour (which MCP23017
// channels drive which loads, the panel protocol, sensor scaling, interlocks).
// The SpaController and the network layers only ever talk to this interface, so
// supporting a new spa is purely a matter of adding a new driver + registering
// it (see SpaDriverRegistry).
#pragma once

#include "drivers/SpaTypes.h"

class SpaDriver {
 public:
  virtual ~SpaDriver() = default;

  // Stable identifier used in config + registry (e.g. "balboa_gs510sz").
  virtual const char* id() const = 0;

  // Initialise hardware. Returns false on fatal init failure.
  virtual bool begin() = 0;

  // What this spa can do.
  virtual const SpaCapabilities& capabilities() const = 0;

  // ---- Actuators -----------------------------------------------------------
  // speed: 0 = off, 1..capabilities().pumpNSpeeds = increasing speed.
  virtual void setPump1(uint8_t speed) = 0;
  virtual void setPump2(uint8_t speed) = 0;
  virtual void setCirculation(bool on) = 0;
  virtual void setOzone(bool on) = 0;
  virtual void setLight(bool on) = 0;
  virtual void setLightColor(uint8_t r, uint8_t g, uint8_t b) { (void)r; (void)g; (void)b; }
  virtual void setHeater(const HeaterRequest& req) = 0;

  // Master contactor — cuts all mains loads at once (safety path).
  virtual void setMasterPower(bool on) = 0;

  // ---- Sensors -------------------------------------------------------------
  // Return NAN on sensor fault (open/short).
  virtual float readWaterTempC() = 0;
  virtual float readHeaterTempC() = 0;

  // Service routine, called frequently from the main loop.
  virtual void loop() = 0;
};
