# Smart-SPA — Findings Log

Open items found while reviewing the design and code. They are logged here for later; the code is not being changed now.

**Sources reviewed (22 Dec 2026):** `docs/SPA Controller documentation.docx`, `README.md`, `SESSION_CONTEXT.md`, photos of the 8 prototype modules (LM393 module front and back)
**Not yet reviewed:** `src/config/Pins.h`

| Status | Meaning |
|---|---|
| Open | Not yet addressed |
| Verify | Needs a hardware measurement or a check |
| Resolved | Closed (add date and resolution) |

---

## F-01 — Panel protocol differs between doc and firmware
- **Area:** Phase 3, VL700S panel / `src/display/vl700s`
- **Status:** Verify
- **Finding:** The doc gives 42 clocks per 20 ms cycle, 39 display bits at 10 µs per bit, and 3 button bits at 60 µs with 3-bit codes (001 = Temp Up, …). The firmware uses a 6-byte / 48-clock frame sent LSB-first, a clock of about 12.5 kHz (kClockHalfUs = 40), and button codes masked with 0x70 (0x10, 0x50, 0x30, 0x60, 0x70).
- **Likely cause:** The firmware was later aligned with `Balboa_Display_Measurements.pdf`, so the doc is probably out of date.
- **Action:** Capture the real panel traffic with a logic analyser. Then update whichever side is wrong (doc and/or firmware timing and segment map).

## F-02 — NTC beta value differs
- **Area:** Phase 2, temperature / `src/hal/NtcSensor`
- **Status:** Open
- **Finding:** The doc uses B ≈ 3950; the firmware uses beta ≈ 3860, fitted to the Balboa charts. The doc's voltage-vs-temperature table, and with it the LM393 threshold of ≈ 1.98 V at 52 °C, comes from the doc's value.
- **Action:** Recalculate the divider table and the 52 °C threshold with the fitted beta. Check against a known resistor before setting the LM393 trimmer, then update the doc.

## F-03 — GPIO 16/17 conflict on WROVER modules
- **Area:** Phase 3, pin map
- **Status:** Resolved (22 Dec 2026)
- **Finding:** Panel clock and data are on GPIO 16 and 17, which a WROVER module would use for PSRAM.
- **Resolution:** The photo shows an "ESP-32U" module (WROOM-32U type, external antenna) on a 38-pin dev board. GPIO 16 and 17 are broken out on the header, so they are free. No change needed.

## F-04 — Pin map in `Pins.h` not yet checked against the doc
- **Area:** `src/config/Pins.h`
- **Status:** Open
- **Finding:** The doc's GPIO allocation (21/22 I2C, 34/35 ADC, 16/17/4 panel, 25/26/27 LED, 32 master) has not been compared with the firmware.
- **Action:** Diff `Pins.h` against section 9 of the doc.

## F-05 — Open sensor wire does not trip the LM393 hardware cutoff
- **Area:** Phase 2, heater protection
- **Status:** Open (by design, but must be tested)
- **Finding:** With the NTC on the high side of the divider, a broken wire reads ≈ 0 V, which looks cold. Only the software catches it; the LM393 does not.
- **Action:** Add a deliberate open-sensor test to bring-up. Optionally consider a hardware window comparator using the LM393's second half.

## F-06 — Leftover chat text at the top of the design doc
- **Area:** `docs/SPA Controller documentation.docx`
- **Status:** Open
- **Finding:** The doc starts with a pasted assistant reply ("I'm hitting a technical limitation…", Option 1/2) before the real content.
- **Action:** Delete the preamble.

## F-07 — Doc lists features the firmware already has as "future"
- **Area:** Doc section 11
- **Status:** Open
- **Finding:** WiFi/MQTT/Home Assistant, OTA, web dashboard, scheduling and energy estimation are listed as future expansion, but the firmware already implements them.
- **Action:** Move them to an "Implemented" section and keep only real future items (contactor feedback, mains monitoring, flow switch, current transformers).

## F-08 — Panel button set: blower/Pump 3 mapping
- **Area:** Phase 3 / driver capabilities
- **Status:** Verify
- **Finding:** The doc's button table includes Pump 2 (Jet2), Pump 3 (Blower) and Mode. The firmware maps Jets → Pump 1 and Blower → Pump 3, and does not list Mode. The spa has no Pump 3 or blower in the retained-components list.
- **Action:** Confirm which buttons the physical VL700S actually has. Then decide what "Blower" should control (for example Pump 2).

## F-09 — 12 V contactor coil voltage margin is tight
- **Area:** Phase 1, relays / power
- **Status:** Verify
- **Finding:** The ULN2803A drops about 1.5 V at 183 mA, so the coil gets about 10.5 V. The minimum pull-in voltage is 9.6 V, which leaves only about 0.9 V (~9%) of margin. PSU tolerance or wiring losses could eat into this.
- **Action:** Trim the DIN-rail PSU to about 12.5–13 V if it is adjustable. Measure the voltage at the coil while it is energised. Check the pull-in rating on the Finder datasheet for the exact coil variant.

## F-10 — ULN2803A is the SOP (SMD) package, with a lower power limit than the doc assumes
- **Area:** Phase 1, relays / doc section 3.7 and BOM
- **Status:** Open (not a problem on the breadboard; must be settled before buying contactors)
- **Finding:** The doc assumes a DIP-18 part and a 2.25 W package limit. The module carries a Toshiba ULN2803AG in SOP-18. Toshiba rates that package at 0.92 W in free air, 1.31 W on a large test PCB, and 0.48 W at 85 °C. With five coils on (Pump 1, Pump 2, heater, ozone, circulation) at 183 mA and the doc's 1.5 V drop, the chip dissipates about 1.4 W. That is over the limit, and the enclosure will be warmer than 25 °C.
- **Options:** (a) two ULN boards with two channels in parallel per coil; (b) one logic-level MOSFET per coil instead of the ULN, which also fixes F-09 and F-13; (c) 24 V coils, which halve the current; (d) contactors or interface relays with lower coil power.
- **Action:** Decide before ordering the contactors and PSU. This reopens the 12 V vs 24 V choice.

## F-11 — LM393 sensor module does not fit the heater cutoff circuit
- **Area:** Phase 2, heater protection (safety-critical)
- **Status:** Open — decided 22 Dec 2026: build the cutoff from a bare LM393 (DIP-8) and a 3296W-103 trimmer (10 kΩ, 25-turn); both are being ordered. The sensor module is set aside and is not used as a stand-in. Until the parts arrive the breadboard runs with a bypass (F-18).
- **Seen on the photos:** 4-pin connector labelled DO, AO, VCC, GND; 2-pin sensor connector; single-turn trimmer; two LEDs; two 10 kΩ resistors on the front, two 1 kΩ ("102") on the back; two capacitors.
- **Measured (22 Dec 2026, module unpowered, sensor unplugged):** AO–VCC ≈ 10 kΩ; AO–GND = 13.1 kΩ; DO–VCC ≈ 10 kΩ.
- **What the measurements establish:**
  - The fixed divider resistor is 10 kΩ on the high side (VCC to AO). The sensor sits between AO and GND. The AO voltage therefore falls as temperature rises: about 2.48 V at 25 °C and 1.67 V at 52 °C on 3.3 V (beta 3860). The doc's divider is the other way round (sensor on the high side, 15 kΩ low side, 1.10 V rising to about 1.96–1.98 V).
  - One sensor cannot sit in both dividers, so the module cannot share Sensor B with the GPIO 35 divider as the doc draws it.
  - DO has a 10 kΩ pull-up to VCC (see F-15).
  - All four resistors are accounted for (divider, pull-up, two LED resistors), so the board has no hysteresis resistor.
- **Interpretation, not measured:** the 13.1 kΩ AO–GND reading is most likely the same 10 kΩ in series with whatever sits between VCC and GND (trimmer, chip), not a separate resistor. A VCC–GND reading of about 3 kΩ would confirm this.
- **Still unknown:** which LM393 input AO reaches, and so whether DO goes low when hot (needed) or when cold. Test: power the module from 3.3 V, put a pot across the sensor connector, and watch DO with a multimeter while lowering the resistance.
- **Alternative considered, not chosen:** plug Sensor B into the module and read AO on GPIO 35. This needs a different divider formula for Sensor B in the firmware (sensor on the low side, 10 kΩ) and still leaves no hysteresis and a single-turn trimmer.
- **Action:** Buy a bare LM393 and build the circuit in section 4.5 of the doc, without the output pull-up. Correct section 1.1 and the BOM, which list the module.

- **Other boards evaluated and rejected (from product photos only):**
  - Comparator board with IN / D / OUT pins and a multi-turn trimmer: usable, but its output goes high when hot, so it needs an added MOSFET inverter (2N7000 or BS170).
  - YL-38 soil-moisture board: same type of circuit as the module above (fixed 10 kΩ sensor divider, single-turn trimmer); no advantage.

## F-12 — Power feed to the ESP32 dev board differs from the doc
- **Area:** Power distribution / doc section 2.1
- **Status:** Open
- **Finding:** The doc feeds the ESP32 from the 3.3 V buck. The ESP32 sits on an expansion board with its own regulators: a DC jack (6.5–16 V) into a linear 1117-5.0, and the dev board's own 1117-3.3. Feeding 12 V into the jack would make the linear regulator drop 7 V and run hot. Connecting the 3.3 V buck to the 3V3 pin puts two regulators on one rail whenever USB is plugged in.
- **Proposal:** Feed the 5 V buck into the board's 5V pin and take 3.3 V for the MCP23017, LM393, level shifter and NTC dividers from the board's 3V3 pin. The 3.3 V buck is then not needed for the prototype.
- **Action:** Confirm the approach. Set the expansion board's jumper so the red "V" pin row carries 3.3 V, and check it with a multimeter. Update the doc.

## F-13 — ULN2803A input drive from 3.3 V logic is marginal, mainly on the heater channel
- **Area:** Phase 1 / Node X
- **Status:** Verify
- **Finding:** The doc says the ULN2803A accepts 3.3 V logic directly. Toshiba's datasheet lists the recommended "input voltage (output on)" as 2.5 V minimum in one revision and 3.5 V in another. On the heater channel the 1 kΩ Node X resistor sits in series with the chip's internal 2.7 kΩ, so the input pin sees roughly 2.8 V (estimate).
- **Action:** With a real coil (or a 68 Ω / 3 W resistor as a 180 mA load), measure the voltage across the ULN output when on, on a normal channel and on the heater channel. If the drop is well above 1.5 V, the driver is not fully on.

## F-14 — Role of RJ45 pins 1 and 2 once the Balboa pack is removed
- **Area:** Phase 3, panel
- **Status:** Verify
- **Finding:** The doc lists pins 1 and 2 as "PWM output, 18 V peak, do not connect" but does not say which side drives them or whether the panel needs them (for example for backlight).
- **Action:** Check `Balboa_Display_Measurements.pdf`. During panel bring-up, note whether the display and backlight work with pins 1 and 2 left open.

## F-15 — Pull-up on the LM393 output defeats the heater fail-safe
- **Area:** Phase 2 / Node X / doc sections 4.5, 4.6, 8.2 (safety-critical)
- **Status:** Open
- **Finding:** The doc puts a 10 kΩ pull-up to 3.3 V on the LM393 output, and that output is wired straight to Node X. When GPA3 is floating (MCP23017 after power-up or reset), the pull-up alone feeds the ULN2803A heater input. Estimate: about 0.15 mA into the input, which is enough to turn a Darlington driver on. Section 8.2 states that floating pins leave every driver off; that is not true for the heater channel.
- **Options:** (a) leave the pull-up out; GPA3 supplies the high level through the 1 kΩ resistor; (b) keep the pull-up and the doc's hysteresis, and put a Schottky diode between Node X and the LM393 output so the pull-up cannot reach Node X.
- **Confirmed on the module:** DO–VCC measures about 10 kΩ, so the LM393 module has this pull-up built in. If the module is used as a stand-in, option (b) is required.
- **Action:** The breadboard plan uses option (a). Measure the real hysteresis in that configuration; a rough estimate is about 0.5 °C, which is less than the doc's 1 °C. Test: reset the MCP23017 with the comparator not tripped and confirm the heater LED stays off.

## F-16 — MCP23017 keeps its outputs if the ESP32 hangs
- **Area:** Doc section 8.1, safety layer 3
- **Status:** Verify
- **Finding:** The doc says an ESP32 crash makes the MCP23017 pins float so all drivers turn off, and marks this as independent of the ESP32. The MCP23017 holds its output state until it is reset or loses power. If the ESP32 hangs without rebooting, the relay outputs stay as they were. GPIO 32 (master contactor) behaves the same way.
- **Action:** Confirm the firmware watchdog forces a reboot on a hang. Consider wiring the MCP23017 RST pin to an ESP32 GPIO or to an external watchdog. Correct the doc.

## F-17 — LM393 on 3.3 V works outside its guaranteed input range at the cutoff threshold
- **Area:** Phase 2, heater protection / doc sections 2.1 and 4.5 (safety-critical)
- **Status:** Open
- **Finding:** The doc powers the LM393 from 3.3 V and sets the threshold at about 1.98 V. TI lists the top of the LM393 input range as 1.5 V below the supply (34.5 V on a 36 V supply), which is 1.8 V on 3.3 V. From memory of the datasheet, the limit over the full temperature range is 2 V below the supply (1.3 V on 3.3 V); verify. At the trip point both inputs sit at about 1.98 V, so both are above the limit and the output state is not guaranteed.
- **Proposal:** Power the LM393 from the 5 V rail. Keep the trimmer and the sensor divider on 3.3 V so the threshold tracks the sensor supply. The open-collector output only pulls Node X low, so no 5 V reaches the ESP32 side. The 5 V rail is derived from 12 V, and the heater contactor cannot pull in without 12 V, so the cutoff is powered whenever the heater can be.
- **Action:** The breadboard plan (section 5) now uses 5 V. Update the doc.

## F-18 — Temporary bypass: the breadboard has no hardware over-temperature cutoff
- **Area:** Phase 2, heater protection (safety-critical)
- **Status:** Open — must be closed before any heater contactor or real heater is connected
- **Finding:** Until the LM393 and trimmer arrive, the LM393 is left out. Node X carries only the 1 kΩ resistor from PA3 and the ULN2803A input. The heater channel is then controlled by the firmware alone.
- **Why this is acceptable for now:** the loads are LEDs. No firmware change is needed, because the cutoff is a hardware-only circuit and Sensor B is still read on GPIO 35.
- **Action:** Build section 5 of `BREADBOARD_WIRING.md` when the parts arrive, run its test (heater LED on with 15 kΩ as Sensor B, off with 5 kΩ), remove the bypass label and close this item.

## F-19 — Trimmer choice for the cutoff threshold
- **Area:** Phase 2, heater protection / BOM
- **Status:** Resolved (22 Dec 2026)
- **Finding:** An RM063 (6 mm single-turn carbon, about 210° of rotation, ±30 % tolerance) was considered. Across 3.3 V, one degree of rotation would move the threshold by about 0.5 °C.
- **Resolution:** A 3296W-103 (10 kΩ, 25-turn cermet) is being ordered instead. It is wired directly across 3.3 V and GND, as in the design doc; one full turn is about 0.13 V, or about 4.5 °C. The two series resistors proposed for the RM063 are dropped.
- **Still to do at calibration:** seal the trimmer setting once it is set.

---

## Prototype bring-up notes (not defects)
- Parts still to buy before full Phase 1/4 testing: ULN2803A, 2× IRLZ44N, RJ45 breakout, 12 V PSU. Contactors and E-Stop can wait; use LEDs with resistors as coil stand-ins.
- Never connect RJ45 pins 1–2 (≈18 V); leave pin 8 open.
- The photographed buck module (MP1584EN) has a 53.6 kΩ / 10 kΩ feedback pair, which sets about 5.1 V. Measure its output before connecting anything.
- The MCP23017 board has its I2C pull-ups (2× 4.7 kΩ) tied to its own VCC. Power it from 3.3 V only, never 5 V.
- The doc states the IRLZ44N is fully on at 3.3 V. The datasheet only specifies it from 4 V gate drive. At 0.2–1 A this should be fine; measure drain-source voltage when on to confirm.
- Headers still to solder: ULN2803A board, MCP23017 board, level shifter, buck module.
- Before 5 V goes to the panel, confirm that the RJ45 breakout's pin 1 matches pin 1 in the doc's table. Numbering can be mirrored between conventions.
- The wiring plan for the breadboard is in `BREADBOARD_WIRING.md`.
- No potentiometer is needed: the wiring plan uses fixed resistors (15 kΩ, 10 kΩ and combinations) to simulate sensor temperatures.
- On order: LM393 (DIP-8) and 3296W-103 trimmer (10 kΩ, 25-turn). Also needed for section 5: one 470 kΩ and one 100 nF.
- A draft PCB (rev A) is in `pcb/`. It is not to be ordered until the breadboard tests are done; F-04, F-10, F-13 and F-16 can still change it. See `pcb/PCB_DRAFT_NOTES.md`.
