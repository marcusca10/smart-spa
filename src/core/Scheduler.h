// Scheduler.h — Evaluates configured schedule windows against the clock.
// Schedules are stored and evaluated in UTC (see ScheduleEntry).
#pragma once

#include <Arduino.h>

#include "config/Config.h"

struct ScheduleDecision {
  bool filtrationRequested = false;  // run circulation + ozone now
  bool heatingAllowed = true;        // permit heater now (default allow)
  bool anyWindowDefined = false;     // false => no schedules => always allow
};

class Scheduler {
 public:
  // Evaluate all schedules for the current local time.
  // Requires NTP/local time to be set; if not, returns "allow everything".
  ScheduleDecision evaluate() const;
};
