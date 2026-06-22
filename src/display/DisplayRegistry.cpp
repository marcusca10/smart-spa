// DisplayRegistry.cpp — Maps display ids to concrete SpaDisplay instances.
#include "display/DisplayRegistry.h"

#include "display/NullDisplay.h"
#include "display/vl700s/Vl700sDisplay.h"

namespace DisplayRegistry {

SpaDisplay* create(const String& id) {
  if (id == "vl700s") {
    return new Vl700sDisplay();
  }
  if (id == "none") {
    return new NullDisplay();
  }
  // Future panels go here, e.g.:
  // if (id == "vl400") return new Vl400Display();
  return nullptr;
}

std::vector<String> available() {
  return {"vl700s", "none"};
}

}  // namespace DisplayRegistry
