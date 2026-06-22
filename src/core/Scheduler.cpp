// Scheduler.cpp
#include "core/Scheduler.h"

#include <time.h>

static bool minutesInWindow(uint16_t nowMin, uint16_t startMin, uint16_t durMin) {
  uint16_t endMin = startMin + durMin;
  if (endMin <= 24 * 60) {
    return nowMin >= startMin && nowMin < endMin;
  }
  // Window wraps past midnight.
  return nowMin >= startMin || nowMin < (endMin - 24 * 60);
}

ScheduleDecision Scheduler::evaluate() const {
  ScheduleDecision d;

  if (g_config.schedules.empty()) {
    // No schedules defined: filtration handled elsewhere, heating always
    // allowed (subject to setpoint + safety).
    d.heatingAllowed = true;
    d.anyWindowDefined = false;
    return d;
  }
  d.anyWindowDefined = true;

  time_t now = time(nullptr);
  struct tm tmNow;
  // Schedules are stored in UTC, so evaluate against UTC time.
  gmtime_r(&now, &tmNow);
  // If time isn't set yet (year < 2020), don't block anything.
  if (tmNow.tm_year + 1900 < 2020) {
    d.heatingAllowed = true;
    d.filtrationRequested = false;
    return d;
  }

  uint16_t nowMin = tmNow.tm_hour * 60 + tmNow.tm_min;
  uint8_t weekdayBit = 1 << tmNow.tm_wday;  // tm_wday: 0=Sun (UTC)

  bool anyHeatingWindow = false;
  bool heatingAllowedNow = false;

  for (const auto& s : g_config.schedules) {
    if (!s.enabled) continue;
    if (!(s.daysMask & weekdayBit)) continue;
    uint16_t startMin = s.startHour * 60 + s.startMinute;
    bool active = minutesInWindow(nowMin, startMin, s.durationMin);

    if (s.runFiltration && active) {
      d.filtrationRequested = true;
    }
    if (s.allowHeating) {
      anyHeatingWindow = true;
      if (active) heatingAllowedNow = true;
    }
  }

  // If at least one schedule restricts heating to windows, only allow during
  // an active heating window; otherwise allow always.
  d.heatingAllowed = anyHeatingWindow ? heatingAllowedNow : true;
  return d;
}
