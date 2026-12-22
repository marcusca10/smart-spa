# Smart-SPA — Breadboard wiring plan (low-voltage prototype)

**Scope:** logic and 12 V side only. No 230 V, no contactors. Each contactor coil and the light are replaced by an LED with a 1 kΩ resistor.

**Diagram:** `BREADBOARD_WIRING.png` shows all the connections below on one page.

![Breadboard wiring diagram](BREADBOARD_WIRING.png)

**Assumptions**
- GPIO numbers come from section 9 of the design doc. They are not yet checked against `src/config/Pins.h` (finding F-04).
- The ESP32 is powered from USB during bring-up.
- The heater cutoff (bare LM393, DIP-8) is **not fitted yet**; the parts are on order. Until then the breadboard runs with the temporary bypass in section 5a, which has no hardware over-temperature cutoff (findings F-11 and F-18).
- On the ESP32 expansion board, use the yellow **S** pin of each row (P21, P34, ...). Black **G** pins are ground.

## 1. Power and ground
| From | To | Note |
|---|---|---|
| 12 V bench supply + | 12 V rail | |
| 12 V bench supply − | GND rail | One common ground for everything |
| 470 µF capacitor | 12 V rail to GND rail | Watch polarity |
| 12 V rail / GND rail | Buck converter input | Pad labels are on the underside; I could not read them from the photo |
| Buck converter output | 5 V rail | Measure first; expect about 5.1 V |
| ESP32 board 3V3 pin | 3.3 V rail | Feeds MCP23017, level shifter LV, sensor dividers, LM393 |
| ESP32 board GND | GND rail | |
| USB cable | ESP32 | Power and programming |

Keep the 5 V rail off the ESP32 board's 5V pin while USB is plugged in (precaution: two 5 V sources). To run without USB later, unplug it, then link the 5 V rail to the 5V pin.

## 2. MCP23017
| MCP23017 pin | To |
|---|---|
| VCC | 3.3 V rail (never 5 V) |
| GND | GND rail |
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| RST, ITA, ITB | Not connected |

The address links on the board already set 0x20.

## 3. ULN2803A and stand-in loads
| MCP23017 | ULN input | ULN output | Stand-in for |
|---|---|---|---|
| PA0 | 1B | 1C | Pump 1 low speed |
| PA1 | 2B | 2C | Pump 1 high speed |
| PA2 | 3B | 3C | Pump 2 |
| PA3 → 1 kΩ → **Node X** | 4B | 4C | Heater |
| PA4 | 5B | 5C | Ozone |
| PA5 | 6B | 6C | Circulation pump |
| PA6 (optional) | 7B | 7C | Spare |

- ULN **GND** → GND rail. ULN **COM** → 12 V rail.
- Each output: 12 V rail → 1 kΩ → LED anode; LED cathode → output pin (1C to 6C).
- Node X is the breadboard row joining the 1 kΩ resistor and 4B. Keep a free hole in it for the LM393.
- Do **not** fit a pull-up resistor on Node X (finding F-15).

## 4. Temperature inputs
Build this twice, once per sensor:

    3.3 V rail → sensor (or test resistor) → node → 15 kΩ → GND rail
                                         node → 100 nF → GND rail
                                         node → GPIO 34 (Sensor A, water)
                                              or GPIO 35 (Sensor B, heater)

Fixed resistors stand in for the sensor (no potentiometer needed). Temperatures use beta 3860:

| Test resistor | How to make it | Simulates | Voltage at the node |
|---|---|---|---|
| 30 kΩ | Two 15 kΩ in series | 25 °C | 1.10 V |
| 15 kΩ | One 15 kΩ | about 42 °C | 1.65 V |
| 10 kΩ | One 10 kΩ | about 52.6 °C (cutoff point) | 1.98 V |
| 5 kΩ | Two 10 kΩ in parallel | about 73 °C | 2.48 V |
| Wire link | | Shorted sensor | 3.3 V |
| Nothing fitted | | Broken sensor wire | 0 V |

## 5. LM393 heater cutoff (bare DIP-8 chip) — fit when the parts arrive
| LM393 pin | To |
|---|---|
| 8 (VCC) | **5 V rail**, with 100 nF to GND close to the chip (finding F-17) |
| 4 (GND) | GND rail |
| 2 (IN−) | Sensor B node (same row as GPIO 35) |
| 3 (IN+) | Trimmer wiper (see below) |
| 1 (OUT) | Node X |
| 1 → 3 | 470 kΩ resistor (hysteresis) |
| 5, 6 | GND rail (unused half) |
| 7 | Not connected |
| Later | LM393 (section 5), when the parts arrive | With the heater commanded on: heater LED on with 15 kΩ as Sensor B, off with 5 kΩ. Then close finding F-18 |

Trimmer (3296W-103, 10 kΩ, 25-turn): one outer pin → 3.3 V rail; other outer pin → GND rail; middle pin (wiper) → pin 3. One full turn moves the wiper by about 0.13 V, which is about 4.5 °C.

Set the wiper to about 1.98 V. The final value depends on finding F-02.

The chip runs from 5 V because a 1.98 V threshold is too close to the top of its input range on 3.3 V. The trimmer and the sensor divider stay on 3.3 V. The output is open-collector, so no 5 V reaches Node X or the ESP32.

When this section is built and tested, remove the bypass label and close finding F-18.

## 5a. Temporary bypass (until the LM393 arrives)
**With the bypass there is no hardware over-temperature cutoff. Use LED stand-ins only. Do not connect a heater contactor or a real heater until section 5 is built and tested.** Put a label on the breadboard saying so.

The bypass needs no extra part and no wire link. The LM393 output can only pull Node X low, so a missing chip behaves like a cutoff that never trips.

| Item | Wiring during the bypass |
|---|---|
| Node X row | Only the 1 kΩ resistor from PA3 and the wire to ULN input 4B. Keep one hole free |
| Sensor B divider | Built as in section 4 and connected to GPIO 35, with a fixed test resistor. The firmware still needs a valid heater temperature |
| LM393, trimmer, 470 kΩ | Not fitted |

Checks that work without the chip:
1. **Normal control:** command the heater on and off; the heater LED follows.
2. **Manual trip:** with the heater commanded on, touch a jumper wire from Node X to the GND rail. The heater LED must go out, and come back when the wire is removed. This is what the LM393 output will do. About 3 mA flows through the 1 kΩ resistor, which is harmless.
3. **Fail-safe:** with the heater commanded on, unplug the MCP23017's VCC wire (or press the ESP32 reset button). The heater LED must go out and stay out until the firmware commands it again.

## 6. MOSFET outputs (IRLZ44N)
Legs with the label facing you: gate, drain, source. The metal tab is connected to drain; keep it clear of other parts.

| Function | Gate | Drain | Source |
|---|---|---|---|
| Light | GPIO 25 → 220 Ω → gate; gate → 10 kΩ → GND | 12 V → 1 kΩ → LED → drain | GND rail |
| Master contactor | GPIO 32 → 220 Ω → gate; gate → 10 kΩ → GND | 12 V → jumper wire → 1 kΩ → LED → drain | GND rail |

The jumper wire stands in for the E-Stop: pull it out to simulate pressing the button. The 1N4007 is only needed once a real coil is fitted.

## 7. Panel link (wire this last)
| From | Level shifter | To |
|---|---|---|
| 3.3 V rail | LV | |
| 5 V rail | HV | |
| GND rail | GND (both) | |
| GPIO 16 (clock) | LV1 → HV1 | RJ45 pin 6 |
| GPIO 17 (display data) | LV2 → HV2 | RJ45 pin 5 |
| GPIO 4 (button data) | LV3 ← HV3 | RJ45 pin 3 |
| GND rail | | RJ45 pin 4 |
| 5 V rail | | RJ45 pin 7 |

RJ45 pins 1, 2, 8 and SH: no wire at all.

Before plugging in the panel:
1. Confirm that pin 1 on the breakout is the same pin 1 as in the doc's table. Pin numbering can be mirrored between conventions.
2. Measure about 5 V between pins 7 and 4, and nothing on pins 1, 2 and 8.

## 8. Bring-up order
| Step | Connect | Check |
|---|---|---|
| 1 | Section 1 only | 12 V, about 5.1 V and 3.3 V on the rails before any module is attached |
| 2 | MCP23017 | Device answers at I2C address 0x20 |
| 3 | ULN2803A and LEDs | Each channel lights only its own LED; all LEDs stay off during boot and reset |
| 4 | Sensor dividers | 30 kΩ reads 1.10 V; 10 kΩ reads 1.98 V; both match the temperature shown by the firmware |
| 5 | MOSFETs | Both LEDs off during boot; master LED goes out when the jumper is pulled |
| 6 | Node X with the bypass (section 5a) | Heater LED follows the command; goes out with a jumper from Node X to GND; stays off while the MCP23017 is unpowered or reset |
| 7 | Panel | Display shows digits; button presses are read |

Headers still to solder: ULN2803A board, MCP23017 board, level shifter, buck converter.
