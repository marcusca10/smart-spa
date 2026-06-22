// SpaError.h — Central, extensible registry of spa error / fault codes.
//
// Each error has:
//   * a stable 2-digit numeric ID — also shown on the physical panel as
//     "E<id>" and published over MQTT;
//   * a machine-readable key — used as a JSON / MQTT field name;
//   * a short human title — shown in the web UI and published over MQTT.
//
// A detailed, per-code explanation (cause, detection, behaviour, recovery)
// lives in docs/ERROR_CODES.md.
//
// To add a new error:
//   1. add an enum value below (keep IDs unique, grouped by tens);
//   2. append a matching row to kSpaErrors[] in SpaError.cpp;
//   3. document it in docs/ERROR_CODES.md.
#pragma once

#include <Arduino.h>

// Numeric error identifiers. Grouped by tens so related faults stay together
// and there is room to extend each category:
//   00      no error / ok
//   10-19   temperature sensor faults
//   20-29   water-flow / circulation faults
//   30-39   temperature safety limits
//   40-49   heater faults
//   50-59   hardware / I-O faults
//   90-99   system faults
enum class SpaErrorCode : uint8_t {
  None              = 0,
  WaterSensorFault  = 11,
  HeaterSensorFault = 12,
  NoFlow            = 21,
  OverTemperature   = 31,
  HeaterFault       = 41,  // reserved (not yet detected)
  RelayIoFault      = 51,  // reserved (not yet detected)
  ConfigFault       = 91,  // reserved (not yet detected)
};

// A single row of the error registry.
struct SpaErrorDef {
  uint8_t     code;   // 2-digit numeric ID (panel "E<code>", MQTT, UI)
  const char* key;    // stable machine key (JSON / MQTT field)
  const char* title;  // short human title (UI + MQTT)
};

// The error registry. Definition lives in SpaError.cpp.
extern const SpaErrorDef kSpaErrors[];
extern const size_t kSpaErrorCount;

// Look up a definition by numeric code. Returns nullptr if unknown.
const SpaErrorDef* spaErrorByCode(uint8_t code);

// Convenience: human title for a code ("" if unknown / None).
const char* spaErrorTitle(uint8_t code);
