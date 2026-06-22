// SpaDriverRegistry.cpp — Maps driver ids to concrete driver instances.
#include "drivers/SpaDriverRegistry.h"

#include "drivers/balboa_gs510sz/BalboaGS510SZDriver.h"

namespace SpaDriverRegistry {

SpaDriver* create(const String& id) {
  // "balboa_vl700s" is the legacy id (the panel name) kept for config
  // backward-compatibility; it maps to the GS510SZ power-pack driver.
  if (id == "balboa_gs510sz" || id == "balboa_vl700s") {
    return new BalboaGS510SZDriver();
  }
  // Future models go here, e.g.:
  // if (id == "balboa_gl2000") return new BalboaGL2000Driver();
  return nullptr;
}

std::vector<String> available() {
  return {"balboa_gs510sz"};
}

}  // namespace SpaDriverRegistry
