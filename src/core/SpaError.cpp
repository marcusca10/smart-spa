// SpaError.cpp — Definition of the spa error registry (see SpaError.h).
#include "core/SpaError.h"

const SpaErrorDef kSpaErrors[] = {
    {(uint8_t)SpaErrorCode::WaterSensorFault,  "water_sensor",  "Water Sensor Fault"},
    {(uint8_t)SpaErrorCode::HeaterSensorFault, "heater_sensor", "Heater Sensor Fault"},
    {(uint8_t)SpaErrorCode::NoFlow,            "no_flow",       "No Water Flow"},
    {(uint8_t)SpaErrorCode::OverTemperature,   "over_temp",     "Water Over-Temperature"},
    {(uint8_t)SpaErrorCode::HeaterFault,       "heater_fault",  "Heater Failure"},
    {(uint8_t)SpaErrorCode::RelayIoFault,      "relay_io",      "Relay I/O Failure"},
    {(uint8_t)SpaErrorCode::ConfigFault,       "config",        "Configuration Error"},
};

const size_t kSpaErrorCount = sizeof(kSpaErrors) / sizeof(kSpaErrors[0]);

const SpaErrorDef* spaErrorByCode(uint8_t code) {
  for (size_t i = 0; i < kSpaErrorCount; i++) {
    if (kSpaErrors[i].code == code) return &kSpaErrors[i];
  }
  return nullptr;
}

const char* spaErrorTitle(uint8_t code) {
  const SpaErrorDef* d = spaErrorByCode(code);
  return d ? d->title : "";
}
