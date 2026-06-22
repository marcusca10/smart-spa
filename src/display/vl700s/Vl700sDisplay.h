// Vl700sDisplay.h — SpaDisplay implementation for the Balboa VL700S panel.
//
// === STATUS: protocol per docs/Balboa_Display_Measurements.pdf ===
// The panel uses a 3-wire synchronous protocol over the RJ45 cable:
//   * Clock        (ESP32 -> panel)  RJ45 pin 6
//   * Display Data (ESP32 -> panel)  RJ45 pin 5   — data TO the display
//   * Button Data  (panel -> ESP32)  RJ45 pin 3   — data FROM the display
// plus 5V (pin 7) and GND (pin 4).
//
// Each frame is SIX bytes (48 clocks), shifted LSB first:
//   byte 0..3 : the four 7-segment display digits
//   byte 4    : indicator flags (arrow up, colon, AM, decimal point, PM)
//   byte 5    : indicator flags (heat light, jets light, blower light)
// While byte 5 is clocked out, the panel returns the pressed-button code on the
// Button Data line (also LSB first). See the documented codes below.
//
// The data model and bit/flag assignments come straight from the measurements
// doc. The exact clock timing (~12-16 kHz observed) and the per-segment bit
// mapping should still be confirmed against the physical panel with a logic
// analyser; tune kClockHalfUs / the glyph table if anything looks shifted.
//
// WARNING: RJ45 pins 1 & 2 carry ~18 V light power and must NEVER be wired to
// the ESP32 or the level shifter. Only clock / display-data / button-data /
// 5V / GND are safe.
#pragma once

#include <Arduino.h>

#include "display/SpaDisplay.h"

class Vl700sDisplay : public SpaDisplay {
 public:
  // ---- Frame geometry (docs/Balboa_Display_Measurements.pdf) ----
  static constexpr uint8_t kFrameBytes = 6;
  static constexpr uint8_t kFrameBits = kFrameBytes * 8;  // 48 clocks
  static constexpr uint16_t kFrameIntervalUs = 20000;     // ~50 Hz refresh
  // Half clock period. Full period ~80 us => ~12.5 kHz (scope showed 12-16 kHz).
  static constexpr uint8_t kClockHalfUs = 40;

  // ---- Byte 4 indicator flags (LSB-first bit values, from the doc) ----
  static constexpr uint8_t kFlagArrowUp = 0x01;
  static constexpr uint8_t kFlagColon = 0x02;
  static constexpr uint8_t kFlagAM = 0x04;
  static constexpr uint8_t kFlagDecimalPoint = 0x08;
  static constexpr uint8_t kFlagPM = 0x10;

  // ---- Byte 5 indicator flags ----
  static constexpr uint8_t kFlagHeatLight = 0x01;
  static constexpr uint8_t kFlagJetsLight = 0x02;
  static constexpr uint8_t kFlagBlowerLight = 0x08;

  // ---- Button codes as read back LSB-first during byte 5 (from the doc) ----
  static constexpr uint8_t kBtnMask = 0x70;
  static constexpr uint8_t kBtnTempUp = 0x10;
  static constexpr uint8_t kBtnTempDown = 0x50;
  static constexpr uint8_t kBtnLight = 0x70;
  static constexpr uint8_t kBtnJets = 0x30;
  static constexpr uint8_t kBtnBlower = 0x60;

  const char* id() const override { return "vl700s"; }
  bool begin() override;
  void setButtonCallback(PanelButtonCallback cb) override { onButton_ = cb; }
  void update(const PanelDisplayState& st) override;
  void loop() override;

 private:
  // Build the 6-byte frame buffer from the current PanelDisplayState (applies
  // the blink phase). Called every frame so blinking animates.
  void encodeFrame();

  // Render the temperature into the four digits + decimal-point flag.
  void encodeTemperature();

  // Render an active error as "E<code>" (two-digit), blinking for attention.
  void encodeError();

  // Drive one complete frame: clock out 48 bits LSB first while sampling the
  // returning button byte.
  void transmitFrame();

  // Map a read-back button byte to a logical SpaButton.
  SpaButton decodeButton(uint8_t code) const;

  uint8_t clockPin_ = 0;
  uint8_t displayDataPin_ = 0;
  uint8_t buttonDataPin_ = 0;

  PanelDisplayState display_;
  uint8_t frame_[kFrameBytes] = {0};

  uint32_t lastFrameUs_ = 0;
  uint32_t lastBlinkMs_ = 0;
  bool blinkOn_ = true;

  SpaButton lastButton_ = SpaButton::None;
  PanelButtonCallback onButton_;
};
