# Smart-SPA — Session context

This file captures the repo-scoped knowledge and the latest session's changes
so the work can be continued (by a human or an AI assistant) on another machine.

---

## Repo knowledge base (architecture, conventions, decisions)

# Smart-SPA firmware (PlatformIO + Arduino, ESP32)

Project replaces a Balboa GS510SZ pack; VL700S panel kept.

### Structure
- src/config (Pins.h, Config.{h,cpp} = JSON on LittleFS)
- src/hal (Mcp23017Bank, NtcSensor)
- src/drivers: SpaDriver interface + SpaDriverRegistry + balboa_gs510sz/BalboaGS510SZDriver (id="balboa_gs510sz"; pack only, no panel). Registry aliases legacy "balboa_vl700s"->GS510SZ.
- src/display: SpaDisplay interface + DisplayRegistry + vl700s/Vl700sDisplay + NullDisplay. Selected separately via config.displayId ("vl700s"|"none"). Vl700sDisplay IMPLEMENTED (no longer scaffold) per docs/Balboa_Display_Measurements.pdf: 3-wire sync, 6-byte/48-clock frame LSB-first (4 digits + flag byte4 arrow/colon/AM/DP/PM + flag byte5 heat/jets/blower lights); button code read back on button-data line during byte5, LSB-first masked 0x70: TempUp0x10/TempDown0x50/Jets0x30->Pump1/Blower0x60->Pump3/Light0x70. kClockHalfUs=40 (~12.5kHz, scope 12-16kHz). Glyph table 0-9+letters. Timing+segment map still need HW logic-analyzer tuning.
- src/core: SpaController (thermostat/safety/energy), Scheduler, SpaState. begin(SpaDriver*, SpaDisplay*); wires display button cb + updateDisplay().
- src/net: WifiManager (STA+AP captive portal), WebInterface (async REST+UI; browser OTA via ElegantOTA at /update), MqttService (ArduinoHA: MQTT+HA discovery+state+cmd callbacks), OtaService (ArduinoOTA IDE push)
- MQTT/HA uses lib `dawidchyrzynski/home-assistant-integration` (ArduinoHA). HomeAssistant.{h,cpp} DELETED; MqttService rewritten. Entities heap-allocated per caps. ArduinoHA callbacks are C fn ptrs -> call g_controller global. Strings (host/user/pass/name/prefix) copied to members (ArduinoHA stores pointers). HADevice uniqueId from MAC.
- Generic MQTT coexists with HA on the SAME ArduinoHA connection via mqtt_.publish/subscribe/onMessage/onConnected (static member fns reach g_mqtt). Topics: <baseTopic>/state (retained JSON), /availability, /cmd/<leaf>. Gated on g_config.mqttBaseTopic non-empty. setBufferSize(768) for JSON. Cmd leaves: setpoint,pump1,pump2,light,heat,ozone,circulation,unit,light_rgb. Heartbeat: loop() republishes generic state every g_config.mqttHeartbeatSec (default 30, 0=disabled; member heartbeatMs_=sec*1000; controller_ stored in begin); JSON has "uptime" sec field for staleness/offline detection (no LWT on generic topic since PubSubClient single LWT used by HA). Heartbeat is GENERIC-only (publishGenericState); never touches HA entities.
- OTA upload: `ayushsharma82/ElegantOTA` v3; needs build flag -DELEGANTOTA_USE_ASYNC_WEBSERVER=1. WebInterface::loop() calls ElegantOTA.loop(); main loop calls g_web.loop().
- MqttService keeps SAME public API (begin/loop/connected/publishState) so main.cpp unchanged except added g_web.loop().
- data/: index.html, style.css, app.js, timezones.js (LittleFS web UI). Tabs: Dashboard, Configuration, Schedule, About. Config sections are collapsible <details class="card"><summary> accordions; dense fields use .cfg-grid (2-col >=520px). One <form id="cfgForm"> WRAPS BOTH #config and #schedule pages (Date&time+Schedules live in Schedule tab). Save via sticky #saveBar (button has form="cfgForm" attr). Change detection: form input/change -> markDirty()/clearDirty(); leaving settings tabs while dirty triggers confirmUnsaved() modal (Save/Discard/Cancel); beforeunload guard. About tab: device info (model/fw/ip/host from status JSON), firmware update link (/update), factory reset (openModal requireCheck -> POST /api/factory-reset). Generic modal: openModal({title,message,buttons,requireCheck,checkText}) returns Promise<value>.
- WebInterface route /api/factory-reset (POST): LittleFS.remove("/config.json") + ESP.restart() -> boots defaults.
- docs/: support documents — SPA Controller documentation.docx, SPA_setup_*.jpg, Balboa_Display_Measurements.pdf (display protocol), Balboa_Temp_Sensor_Chart.pdf + Balboa_Resistance_Chart.gif (NTC thermistor R/T curves).
- NtcSensor: Balboa NTC R0=30k@25C, beta fitted to docs charts = 3860 K (was 3950). Driver BalboaGS510SZDriver.cpp passes 3860 for both water+heater sensors. seriesR=15k divider.

### Key conventions / decisions
- New spa model = new SpaDriver subclass + 1 line in SpaDriverRegistry::create.
- New panel = new SpaDisplay subclass + 1 line in DisplayRegistry::create.
- Driver (pack) and display (panel) are configured SEPARATELY: driverId + displayId.
- Capabilities struct drives UI/MQTT/HA adaptively. (hasPanel removed; display owns this.)
- VL700S display IMPLEMENTED from docs/Balboa_Display_Measurements.pdf (was scaffold); timing/segment map still need logic-analyzer tuning on hardware.
- Units switchable C/F in web UI; MQTT/HA always Celsius.
- Schedules stored + evaluated in UTC (Scheduler uses gmtime_r). Web UI edits in local tz and converts via Intl offset (timezones.js IANA->POSIX map).
- Timezone: dropdown + browser detection; config has tzName (IANA) + timezone (POSIX).
- NTP: up to 3 servers via configTzTime. Fields ntpServer/ntpServer2/ntpServer3.
- LEDC PWM guarded for arduino-esp32 core 2.x vs 3.x.
- Build: `pio run -t upload` then `pio run -t uploadfs`. PIO not installed on the authoring machine.

### Open items
- Panel protocol verification on hardware (clock timing kClockHalfUs, per-segment bit map).
- Confirm user's POSIX timezone.
- RGB light upgrade: set caps_.lightRgb=true in BalboaGS510SZDriver.

---

## Most recent session — changelog

1. **Dual MQTT**: kept ArduinoHA (Home Assistant) AND added a generic plain-MQTT
   layer on the SAME connection (topics <baseTopic>/state, /availability, /cmd/<leaf>).
2. **Configurable heartbeat**: `mqttHeartbeatSec` (default 30, 0 = disabled). Republishes
   the generic state JSON (with an `uptime` field for offline/staleness detection).
   Heartbeat is generic-only and never touches HA entities. Added the field to the web UI.
3. **docs/ folder**: gathered support docs (the .docx, setup .jpg, display-measurement PDF,
   and the two NTC charts) into docs/.
4. **NTC calibration**: re-fitted thermistor Beta to the measured charts -> 3860 K
   (was generic 3950). Updated NtcSensor.h default + member, and both sensor.begin()
   calls in BalboaGS510SZDriver.cpp.
5. **VL700S display driver**: fully implemented the protocol from the reverse-engineering
   PDF (6-byte / 48-clock LSB-first frame, flag bytes, button read-back, glyph table,
   temperature rendering, blink, indicator lights). Replaced the old scaffold.
6. **Web UI cleanup**: Configuration page reorganized into collapsible accordion sections
   with a responsive two-column grid.
7. **New tabs**:
   - **Schedule** tab: Date & time (timezone + NTP) + Schedules.
   - **About** tab: device info, firmware update link, and a guarded **factory reset**
     (modal with "I understand" checkbox -> POST /api/factory-reset, which deletes
     /config.json and reboots to defaults).
8. **Change detection**: Configuration + Schedule share one form; a sticky save bar appears
   on edits; leaving the settings tabs while dirty prompts Save / Discard / Cancel; a
   beforeunload guard warns on reload/close.

### NOT yet done
- No compilation/validation has happened — PlatformIO is not installed on the authoring
  machine. The first `pio run` on the build machine is the first real test.
- Deferred (deemed unnecessary for now): switching NtcSensor to a chart lookup table for
  tighter accuracy at temperature extremes (single Beta 3860 is well-fitted for 25-40C).
