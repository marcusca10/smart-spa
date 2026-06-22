// SpaDisplay.h — Abstract interface for a physical spa control panel / display.
//
// A "display" is selected independently from the spa "driver" (the power pack),
// so the same GS510SZ pack can be paired with different panels (VL700S today,
// others later) by changing config.displayId. The display is responsible for:
//   * rendering the current spa state on its segments/LCD/LEDs, and
//   * decoding panel button presses into SpaButton events.
#pragma once

#include "drivers/SpaTypes.h"

class SpaDisplay {
 public:
  virtual ~SpaDisplay() = default;

  // Stable identifier used in config + registry (e.g. "vl700s", "none").
  virtual const char* id() const = 0;

  // Initialise the panel hardware. Returns false on fatal init failure.
  virtual bool begin() = 0;

  // Register a callback for decoded button presses.
  virtual void setButtonCallback(PanelButtonCallback cb) = 0;

  // Push the values the controller wants shown on the panel.
  virtual void update(const PanelDisplayState& st) = 0;

  // Service routine, called frequently from the main loop.
  virtual void loop() = 0;
};
