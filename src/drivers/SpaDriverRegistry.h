// SpaDriverRegistry.h — Factory that creates a SpaDriver from its string id.
//
// To add a new spa model:
//   1. Implement a SpaDriver subclass under src/drivers/<model>/.
//   2. Add one line to SpaDriverRegistry::create() returning a new instance.
//   3. The id you choose becomes selectable as config.driverId in the web UI.
#pragma once

#include <vector>

#include "drivers/SpaDriver.h"

namespace SpaDriverRegistry {

// Create a driver for the given id, or nullptr if unknown.
// Caller owns the returned pointer.
SpaDriver* create(const String& id);

// List of known driver ids (for the web UI dropdown).
std::vector<String> available();

}  // namespace SpaDriverRegistry
