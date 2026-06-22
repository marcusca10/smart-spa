# Smart-SPA — ESP32 Spa Controller

A custom ESP32 firmware that replaces the original Balboa **GS510SZ** spa pack,
driving all original loads (pumps, heater, ozone, circulation, light) through
relays/contactors while keeping the original **VL700S** control panel. It adds
WiFi, a configuration web interface, MQTT and full Home Assistant integration.

> ⚠️ **Mains voltage & safety.** This project switches 230 V loads and a 3 kW
> heater. Wiring must be done by a competent person. The firmware preserves the
> hardware safety layers described in the design doc (LM393 hardware over-temp
> cutoff, master contactor + E-Stop, fail-safe "all off" on boot/crash). Never
> defeat them. RJ45 panel pins 1 & 2 carry ~18 V and must **not** be connected
> to the ESP32.

## Features

- **Model "driver" abstraction** — all power-pack hardware behaviour is
  isolated in a `SpaDriver` (see `src/drivers/`). New spa models are added by
  writing a new driver and registering it; the rest of the firmware adapts via
  advertised `SpaCapabilities`.
- **Separate display abstraction** — the physical control panel is a
  `SpaDisplay` (see `src/display/`), selected independently of the spa driver
  via `displayId` (e.g. `vl700s`, or `none` for headless web/MQTT control).
- **Temperature** — dual Balboa M7 NTC sensing, thermostat with hysteresis,
  flow-fault detection (sensor differential), sensor open/short detection.
- **WiFi** — station mode with **access-point + captive-portal fallback** so the
  spa is always controllable, with or without a network.
- **Web UI** — responsive dashboard (controls + live status) and full
  configuration, served from LittleFS. Browser-based firmware (OTA) upload.
- **MQTT + Home Assistant** — state publishing, command topics, and automatic
  HA discovery (climate, switches, select, sensors, fault binary sensors).
- **Schedules** — NTP-based filtration/heating windows. Times are entered in the
  spa's local timezone in the web UI but **stored and evaluated in UTC**. The
  timezone is chosen from a dropdown (with one-click browser **detection**) and
  up to three **NTP servers** are configurable.
- **Energy estimation** — per-load wattage integrated into kWh.
- **OTA** — ArduinoOTA (IDE/PlatformIO) and browser upload.

## Project layout

```text
platformio.ini            Build config, libraries, partitions
partitions.csv            Dual OTA app slots + LittleFS
docs/                     Support documents (hardware doc, scope captures,
                          Balboa display protocol + thermistor charts)
data/                     Web UI (uploaded to LittleFS)
  index.html  style.css  app.js
src/
  main.cpp                Boot + main loop
  config/
    Pins.h                Central GPIO map (from hardware doc)
    Config.{h,cpp}        Persistent JSON config on LittleFS
  hal/                    Hardware abstraction (model-independent)
    Mcp23017Bank.{h,cpp}  Relay/contactor bank via MCP23017 + ULN2803A
    NtcSensor.{h,cpp}     NTC thermistor reading (Beta model; R0=30k@25C,
                          beta~3860 fitted to docs/ Balboa charts)
  drivers/                Spa "drivers" (power-pack, model-specific)
    SpaTypes.h            Capabilities, state, panel + button types
    SpaDriver.h           Abstract driver interface
    SpaDriverRegistry.*   id -> driver factory
    balboa_gs510sz/
      BalboaGS510SZDriver.* This build's driver (channel map, sensors, LED)
  display/                Control panels / displays (selectable separately)
    SpaDisplay.h          Abstract display interface
    DisplayRegistry.*     id -> display factory
    NullDisplay.h         Headless / no panel
    vl700s/
      Vl700sDisplay.*      VL700S 3-wire panel protocol (see notes)
  core/
    SpaState.h            Single source of truth for current state
    SpaController.{h,cpp} Thermostat, safety, schedules, energy, panel UI
    Scheduler.{h,cpp}     Evaluates schedule windows
  net/
    WifiManager.*         STA + AP fallback + captive portal
    WebInterface.*        Async HTTP: UI, REST API; browser OTA via ElegantOTA
    MqttService.*         MQTT + Home Assistant (ArduinoHA) + generic topics
    OtaService.*          ArduinoOTA (IDE/PlatformIO push)
  util/Log.h
```

## Build & flash

Requires [PlatformIO](https://platformio.org/).

```bash
# 1. Build and upload the firmware
pio run -t upload

# 2. Upload the web UI to LittleFS (do this after firmware, and after UI edits)
pio run -t uploadfs

# 3. Watch logs
pio device monitor
```

First boot with no saved WiFi starts an access point **`Smart-SPA-Setup`**
(password `spa12345`). Connect to it, open any page (captive portal redirects to
the dashboard), go to **Configuration**, enter your WiFi + MQTT details, save,
and the controller reboots onto your network.

## Hardware mapping (this build)

GPIO assignments live in [src/config/Pins.h](src/config/Pins.h). MCP23017 Port A
channel → load mapping lives in
[BalboaGS510SZDriver.h](src/drivers/balboa_gs510sz/BalboaGS510SZDriver.h):

| Channel (GPA) | Load              |
|---------------|-------------------|
| 0             | Pump 1 Low        |
| 1             | Pump 1 High       |
| 2             | Pump 2            |
| 3             | Heater (Node X)   |
| 4             | Ozone             |
| 5             | Circulation       |

## MQTT & Home Assistant

MQTT and Home Assistant are handled by the
[ArduinoHA](https://github.com/dawidchyrzynski/arduino-home-assistant) library.
It publishes MQTT discovery automatically, so the spa appears in Home Assistant
as a single device with these entities (created only if the driver advertises
the capability):

- **Climate** — setpoint, current water temperature, heat/off mode, action
- **Pump 1** — `select` (Off/Low/High), **Pump 2 / Light / Ozone / Circulation** — `switch`
- **Sensors** — water temp, heater temp, power, energy
- **Binary sensors** — sensor fault, flow fault, over-temperature

The discovery prefix is configurable (default `homeassistant`). The library owns
the topic structure, availability (LWT) and reconnection; entity state is pushed
on every controller change. Enabling MQTT therefore also enables HA discovery.

### Generic MQTT topics

Alongside Home Assistant, a plain MQTT interface runs on the **same** broker
connection so any client (Node-RED, scripts, other dashboards) can integrate.
Base topic configurable (default `smartspa`):

- `smartspa/availability` — `online` (published retained on connect)
- `smartspa/state` — retained JSON snapshot, published on every state change and
  on a heartbeat interval (`mqttHeartbeatSec`, default 30 s; set `0` to disable).
  Includes an `uptime` (seconds) field, so a consumer can treat the spa as
  offline when `uptime` stops advancing.
- `smartspa/cmd/<leaf>` — commands: `setpoint`, `pump1` (`OFF`/`LOW`/`HIGH`),
  `pump2`, `light`, `heat`, `ozone`, `circulation`, `unit` (`C`/`F`),
  `light_rgb` (`R,G,B`). Booleans accept `on/off/1/0/true/false`.

Leave the base topic empty to disable the generic layer and keep HA only.

Browser-based firmware/filesystem updates are served at `/update` by
[ElegantOTA](https://github.com/ayushsharma82/ElegantOTA); the dashboard links to
it from the Firmware update card.

## VL700S display driver

The VL700S panel uses a 3-wire synchronous protocol over the RJ45 cable (clock,
display-data out, button-data in, plus 5V/GND).
[Vl700sDisplay.cpp](src/display/vl700s/Vl700sDisplay.cpp) implements the frame
format reverse-engineered in
[docs/Balboa_Display_Measurements.pdf](docs/Balboa_Display_Measurements.pdf):
a 6-byte (48-clock) frame shifted **LSB first** — four 7-segment digits, a flag
byte (arrow/colon/AM/decimal-point/PM) and a flag byte (heat/jets/blower
lights) — while the panel returns the pressed-button code on the button-data
line during the last byte. Temperature rendering, indicator lights, setpoint
blink and button decoding are all handled.

The clock timing (~12–16 kHz observed) and the per-segment bit mapping are taken
from the scope captures; **fine-tune `kClockHalfUs` and the glyph table against
the physical panel** if anything looks shifted. All other functionality (web,
MQTT, HA, thermostat, safety) is independent of the panel — set `displayId` to
`none` to run headless.

> ⚠️ RJ45 pins 1 & 2 carry ~18 V light power. Never wire them to the ESP32 or
> the level shifter — only clock / display-data / button-data / 5V / GND.

## Adding a new spa model

1. Create `src/drivers/<model>/<Model>Driver.{h,cpp}` implementing `SpaDriver`.
2. Fill in its `SpaCapabilities` and map logical devices to your hardware.
3. Register it in
   [SpaDriverRegistry.cpp](src/drivers/SpaDriverRegistry.cpp).
4. Select it via `driverId` in the web Configuration page.

## Adding a new display / panel

1. Create `src/display/<panel>/<Panel>Display.{h,cpp}` implementing
   `SpaDisplay`.
2. Register it in
   [DisplayRegistry.cpp](src/display/DisplayRegistry.cpp).
3. Select it via `displayId` in the web Configuration page.
