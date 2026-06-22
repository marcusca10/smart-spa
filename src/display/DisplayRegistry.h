// DisplayRegistry.h — Factory that maps display ids to SpaDisplay instances.
//
// To add a new panel:
//   1. Implement SpaDisplay in src/display/<panel>/.
//   2. Add a branch in DisplayRegistry::create() and an entry in available().
//   3. The id you choose becomes selectable as config.displayId in the web UI.
#pragma once

#include <Arduino.h>

#include <vector>

#include "display/SpaDisplay.h"

namespace DisplayRegistry {

// Returns a heap-allocated display for the given id, or nullptr if unknown.
SpaDisplay* create(const String& id);

// Ids selectable in the web UI.
std::vector<String> available();

}  // namespace DisplayRegistry
