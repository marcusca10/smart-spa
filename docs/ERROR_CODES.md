s, go# Smart-SPA Error Codes

This document is the detailed reference for the spa error / fault codes defined
in [`src/core/SpaError.h`](../src/core/SpaError.h) and
[`src/core/SpaError.cpp`](../src/core/SpaError.cpp).

Each error has:

- **ID** — a stable 2-digit numeric code. It is shown on the physical VL700S
  panel as `E<ID>`, published over MQTT and used by the web UI.
- **Key** — a machine-readable identifier used as a JSON / MQTT field name.
- **Title** — a short human-readable label shown in the web UI and published
  over MQTT.

IDs are grouped by tens so related faults stay together and each category has
room to grow:

| Range | Category |
|-------|----------|
| 00 | No error / OK |
| 10–19 | Temperature sensor faults |
| 20–29 | Water-flow / circulation faults |
| 30–39 | Temperature safety limits |
| 40–49 | Heater faults |
| 50–59 | Hardware / I-O faults |
| 90–99 | System faults |

## Summary

| ID | Key | Title | Detected today | Heater disabled |
|----|-----|-------|:--------------:|:---------------:|
| 11 | `water_sensor` | Water Sensor Fault | Yes | Yes |
| 12 | `heater_sensor` | Heater Sensor Fault | Yes | Yes |
| 21 | `no_flow` | No Water Flow | Yes | Yes |
| 31 | `over_temp` | Water Over-Temperature | Yes | Yes |
| 41 | `heater_fault` | Heater Failure | Planned | Yes |
| 51 | `relay_io` | Relay I/O Failure | Planned | Yes |
| 91 | `config` | Configuration Error | Planned | No |

---

## 11 — Water Sensor Fault

- **Key:** `water_sensor`
- **Cause:** The water-temperature NTC thermistor reads an implausible value,
  indicating an open or shorted wire / connector.
- **Detection:** [`NtcSensor::readC()`](../src/hal/NtcSensor.cpp) returns `NAN`
  when the divider junction voltage falls outside `0.20 V … 3.10 V`, when the
  computed resistance is non-positive, or when the resulting temperature is
  outside `-20 °C … 90 °C`. The controller flags the fault when
  `readWaterTempC()` returns `NAN`
  (see [`SpaController::runControl()`](../src/core/SpaController.cpp)).
- **Behaviour:** The heater and any heating-driven circulation are inhibited
  for safety. A warning is logged (`sensor fault: heater disabled`).
- **Recovery:** Clears automatically once the sensor reads a valid temperature
  again. Check the sensor wiring and connector at the power pack.

## 12 — Heater Sensor Fault

- **Key:** `heater_sensor`
- **Cause:** The heater-temperature NTC thermistor reads an implausible value
  (open / shorted wire or connector).
- **Detection:** Same voltage / resistance / range checks as code 11, applied
  to `readHeaterTempC()`.
- **Behaviour:** The heater and heating-driven circulation are inhibited. The
  heater sensor is also required for the no-flow check (code 21), which is
  skipped while this fault is active.
- **Recovery:** Clears automatically once the sensor reads a valid temperature.
  Check the heater-sensor wiring and connector.

> Note: the legacy combined `sensorFault` flag is still published (true when
> **either** sensor is invalid) for backward compatibility, but the aggregated
> error list reports the water (11) and heater (12) sensors independently.

## 21 — No Water Flow

- **Key:** `no_flow`
- **Cause:** The water and heater sensors diverge by more than the configured
  threshold, which implies water is not flowing across the heater (blocked
  filter, air lock, failed circulation pump, etc.).
- **Detection:** In
  [`SpaController::runControl()`](../src/core/SpaController.cpp),
  `|waterTempC − heaterTempC| > flowFaultDeltaC`
  (`flowFaultDeltaC` defaults to `5.0 °C`, configurable in the web UI). The
  check is skipped while a sensor fault (11 / 12) is active.
- **Behaviour:** The heater is inhibited to prevent dry-firing / local
  boiling. A warning is logged with the measured delta.
- **Recovery:** Clears automatically once the two temperatures converge. Check
  the filter, circulation pump and for air locks.

## 31 — Water Over-Temperature

- **Key:** `over_temp`
- **Cause:** Water temperature exceeds the configured maximum, acting as a
  software backup to the independent LM393 hardware cutoff (Node X, ~52 °C).
- **Detection:** In
  [`SpaController::runControl()`](../src/core/SpaController.cpp),
  `waterTempC ≥ maxSetpointC + 2.0 °C` (with `maxSetpointC` from config,
  default `40 °C`).
- **Behaviour:** The heater is inhibited. The LM393 hardware path can pull the
  heater node low independently regardless of firmware state, so the hardware
  limit still applies even if firmware is unresponsive.
- **Recovery:** Clears automatically once the water cools below the threshold.
  Investigate why the setpoint was overshot (stuck heater relay, sensor
  placement).

## 41 — Heater Failure *(reserved / planned)*

- **Key:** `heater_fault`
- **Cause:** The heater is energised but the heater temperature does not rise
  as expected (failed element, open thermal fuse, contactor not closing).
- **Detection:** Not yet implemented. Intended approach: monitor heater
  temperature trend while `heating == true` and flag if there is no rise over a
  timeout window.
- **Behaviour (planned):** Inhibit the heater and surface the fault.
- **Recovery:** Manual — inspect the heater element, thermal fuse and
  contactor.

## 51 — Relay I/O Failure *(reserved / planned)*

- **Key:** `relay_io`
- **Cause:** The MCP23017 relay-bank expander failed to initialise or stopped
  responding on the I2C bus.
- **Detection:** Not yet surfaced as state. Today
  [`BalboaGS510SZDriver::begin()`](../src/drivers/balboa_gs510sz/BalboaGS510SZDriver.cpp)
  logs the result of `relays_.begin(...)` but does not raise an error code.
  Intended approach: propagate the init / bus failure into this code.
- **Behaviour (planned):** Treat as a hard fault — outputs cannot be trusted,
  so the master contactor should be opened.
- **Recovery:** Manual — check the I2C wiring and MCP23017 address.

## 91 — Configuration Error *(reserved / planned)*

- **Key:** `config`
- **Cause:** Stored configuration could not be loaded / parsed and defaults
  were applied.
- **Detection:** Not yet surfaced as state. Intended approach: raise when
  [`Config::load()`](../src/config/Config.cpp) fails.
- **Behaviour (planned):** Informational only; the spa runs on safe defaults.
- **Recovery:** Re-save configuration from the web UI.

---

## Extending the table

1. Add an enum value to `SpaErrorCode` in
   [`src/core/SpaError.h`](../src/core/SpaError.h), keeping the 2-digit ID
   unique and within the correct tens-range.
2. Append a matching `{ code, key, title }` row to `kSpaErrors[]` in
   [`src/core/SpaError.cpp`](../src/core/SpaError.cpp).
3. Document the new code with a section in this file (cause, detection,
   behaviour, recovery).
