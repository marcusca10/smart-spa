# Smart-SPA controller board — rev A draft

**Status: draft. Do not order until the breadboard tests are done and the checks below are closed.**

| File | What it is |
|---|---|
| `smart-spa-controller.kicad_pcb` | The board: 100 × 100 mm, 2 layers, all through-hole, fully routed. Needs KiCad 7 or later. |
| `smart-spa-controller_preview.png` | Picture of the layout (red: top copper, blue: bottom copper). |
| `smart-spa-controller_generate.py` | Script that places, routes, checks and writes the board. Used to make changes later. |

There is no schematic file. The board follows `BREADBOARD_WIRING.md`.

## How it was checked
- KiCad was not available where the file was made, so the file has **not been opened in KiCad** and KiCad's design rule check has not been run. Do both first.
- The generator's own checks pass: no overlapping parts, every net connected, no shorts, smallest copper gap 0.22 mm (rule used: 0.2 mm).
- Footprints are drawn from typical part dimensions, not from KiCad's libraries or from your parts.

## What is on the board
| Area | Parts |
|---|---|
| Centre top | A1: sockets for the 38-pin ESP32 dev board, USB end at the top edge. The right-hand row is doubled, so boards with 22.86 mm or 25.4 mm row spacing both fit. R1, R2, R5, R6 sit under the module. |
| Top left | J1 panel header (5V, GND, CLK, DSP, BTN: wire to RJ45 pins 7, 4, 6, 5, 3). A2: socket for the 4-channel level shifter module. |
| Left edge | Terminals for the light, the E-Stop loop and the master contactor coil. Q1, Q2 (IRLZ44N), gate resistors, D1 flyback diode. J13 expansion header (3V3, GND, GPIO 26, 27, 33, MCP23017 reset). |
| Top right | J2 12 V input, C1, 5 V supply (U4 or J3, see below), JP1 jumper between the 5 V rail and the ESP32 5V pin. |
| Right edge | J4, J5 sensor terminals. U3 LM393, RV1 trimmer, R7, J6 test header (Node X, VREF, GND). |
| Bottom | U1 MCP23017, U2 ULN2803A, K1–K7 coil terminals (left pin +12 V, right pin switched). |

## Where the board differs from the breadboard
- **Bare chips in place of two modules.** U1 (MCP23017, DIP-28) and U2 (ULN2803A, DIP-18) replace the module boards. The module's support parts are on the board: R1, R2 (I2C pull-ups), R3 (reset pull-up), C2, address pins to GND (0x20).
- **5 V supply: fit one of two.** U4 is a 3-pin switching regulator such as the Recom R-78E5.0-1.0 (5 V, 1 A, 8–28 V input, 11.6 × 8.5 mm, same pin order as a 78xx: In, GND, Out). J3 is a 4-pin header (12V, GND, GND, 5V) for wiring in the MP1584 module instead.
- **JP1.** Open it while the ESP32 is on USB; close it to power the ESP32 from the board.
- **ULN2803A channel order.** PA0–PA6 use ULN channels 8 down to 2 so the tracks do not cross. Function is unchanged: PA0 still switches K1, PA3 (through Node X) still switches K4 (heater).
- **Additions:** D1 across the master coil, J6 test header, J13 expansion header, four M3 mounting holes.
- **LM393 circuit as in section 5 of the wiring plan:** 5 V supply, trimmer across 3.3 V, 470 kΩ feedback, no pull-up on the output.

## Parts list
| Ref | Part |
|---|---|
| A1 | ESP32 38-pin dev board, on 1×19 female headers |
| A2 | 4-channel BSS138 level shifter module, on 1×6 female headers |
| U1 | MCP23017-E/SP (DIP-28) |
| U2 | ULN2803A (DIP-18) |
| U3 | LM393 (DIP-8) |
| U4 | 5 V / 1 A switching regulator, SIP-3 (or MP1584 module on J3) |
| Q1, Q2 | IRLZ44N |
| D1 | 1N4007 |
| RV1 | 3296W-103 (10 kΩ, 25-turn) |
| R1, R2 | 4.7 kΩ |
| R3, R9, R11 | 10 kΩ |
| R4 | 1 kΩ |
| R5, R6 | 15 kΩ |
| R7 | 470 kΩ |
| R8, R10 | 220 Ω |
| C1 | 470 µF / 25 V, 10 mm diameter, 5 mm pitch |
| C2–C5 | 100 nF, 5 mm pitch |
| J2, J4, J5, J10–J12, J21–J27 | 2-pin screw terminal, 5.08 mm pitch (13 pieces) |
| J1, J3, J6, J13, JP1 | 2.54 mm pin headers: 1×5, 1×4, 1×3, 1×6, 1×2 with jumper |

## Checks before ordering
1. Open the file in KiCad and run the design rule check.
2. **ESP32 socket:** compare the pin names with your dev board. The footprint follows the Espressif DevKitC V4 order, with CLK top left and 5V top right when the USB end is up.
3. **Level shifter socket:** it assumes the pin order 1, 2, V, GND, 3, 4 on both rows and 10.16 mm between the rows. Compare with your module.
4. **Screw terminals, C1 and U4:** compare pin pitch and body size with the parts you buy.
5. **Open findings that can change the board:** F-04 (GPIO map vs `Pins.h`), F-10 (ULN2803A heat with 12 V coils; the DIP package is rated 1.47 W at 25 °C), F-13 (3.3 V drive of the ULN2803A), F-16 (MCP23017 reset; its pin is brought out on J13).
6. **Track widths:** 12 V, GND and the light, master and E-Stop tracks are 1.0 mm; coil outputs and 5 V / 3.3 V are 0.5 mm; signals are 0.3 mm. Confirm the light's current before relying on the 1.0 mm tracks. There is no ground pour; add one in KiCad if you want it.
7. The board carries low voltage only. Keep all 230 V wiring off it.
