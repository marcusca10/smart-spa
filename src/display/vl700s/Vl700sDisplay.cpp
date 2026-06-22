// Vl700sDisplay.cpp — Balboa VL700S panel protocol.
// See Vl700sDisplay.h and docs/Balboa_Display_Measurements.pdf.
#include "display/vl700s/Vl700sDisplay.h"

#include <math.h>

#include "config/Pins.h"
#include "util/Log.h"

#define TAG "vl700s"

namespace {

// 7-segment glyphs in the conventional "gfedcba" bit order (bit0 = segment a).
// The frame is clocked LSB first, so segment a is shifted out first.
constexpr uint8_t kSegBlank = 0x00;
constexpr uint8_t kSegDash = 0x40;  // g only

constexpr uint8_t kDigit[10] = {
    0x3F,  // 0
    0x06,  // 1
    0x5B,  // 2
    0x4F,  // 3
    0x66,  // 4
    0x6D,  // 5
    0x7D,  // 6
    0x07,  // 7
    0x7F,  // 8
    0x6F,  // 9
};

// Letter glyphs used by the panel ("35.0C", "SSET", "34.0F", error text...).
uint8_t glyph(char c) {
  switch (c) {
    case '0' ... '9': return kDigit[c - '0'];
    case ' ':         return kSegBlank;
    case '-':         return kSegDash;
    case 'C':         return 0x39;
    case 'F':         return 0x71;
    case 'E':         return 0x79;
    case 'S':         return 0x6D;  // same as '5'
    case 'T': case 't': return 0x78;
    case 'd':         return 0x5E;
    case 'o':         return 0x5C;
    case 'n':         return 0x54;
    case 'r':         return 0x50;
    case 'P':         return 0x73;
    case 'H':         return 0x76;
    case 'L':         return 0x38;
    default:          return kSegBlank;
  }
}

}  // namespace

bool Vl700sDisplay::begin() {
  clockPin_ = pins::PANEL_CLOCK;
  displayDataPin_ = pins::PANEL_DISPLAY_DATA;
  buttonDataPin_ = pins::PANEL_BUTTON_DATA;

  pinMode(clockPin_, OUTPUT);
  pinMode(displayDataPin_, OUTPUT);
  pinMode(buttonDataPin_, INPUT);
  digitalWrite(clockPin_, LOW);
  digitalWrite(displayDataPin_, LOW);

  LOGI(TAG, "VL700S display initialised (clk=%u data=%u btn=%u)", clockPin_,
       displayDataPin_, buttonDataPin_);
  return true;
}

void Vl700sDisplay::update(const PanelDisplayState& st) { display_ = st; }

void Vl700sDisplay::encodeTemperature() {
  float t = display_.temperatureC;
  if (display_.useFahrenheit) {
    t = t * 9.0f / 5.0f + 32.0f;
  }

  bool dp = false;
  char d[3] = {' ', ' ', ' '};  // three numeric positions
  char unit = display_.useFahrenheit ? 'F' : 'C';

  if (display_.useFahrenheit) {
    // Whole degrees, e.g. " 98F" / "104F".
    int v = (int)lroundf(t);
    if (v < 0) v = 0;
    if (v > 199) v = 199;
    d[0] = (v >= 100) ? char('0' + (v / 100)) : ' ';
    d[1] = (v >= 10) ? char('0' + ((v / 10) % 10)) : ' ';
    d[2] = char('0' + (v % 10));
  } else {
    // Tenths with decimal point, e.g. " 5.0C" / "35.0C".
    int v = (int)lroundf(t * 10.0f);  // tenths
    if (v < 0) v = 0;
    if (v > 999) v = 999;
    d[0] = (v >= 100) ? char('0' + (v / 100)) : ' ';
    d[1] = char('0' + ((v / 10) % 10));
    d[2] = char('0' + (v % 10));
    dp = true;  // decimal point sits between digit 1 (tens) and digit 2
  }

  // Blink: blank the numeric digits on the off phase (e.g. editing setpoint).
  bool show = !(display_.blink && !blinkOn_);

  frame_[0] = show ? glyph(d[0]) : kSegBlank;
  frame_[1] = show ? glyph(d[1]) : kSegBlank;
  frame_[2] = show ? glyph(d[2]) : kSegBlank;
  frame_[3] = glyph(unit);

  if (dp && show) {
    frame_[4] |= kFlagDecimalPoint;
  }
}

void Vl700sDisplay::encodeError() {
  // Two-digit code as "E<tens><ones>", blinking to draw attention.
  uint8_t code = display_.errorCode;
  uint8_t tens = (code / 10) % 10;
  uint8_t ones = code % 10;

  if (blinkOn_) {
    frame_[0] = glyph('E');
    frame_[1] = glyph(char('0' + tens));
    frame_[2] = glyph(char('0' + ones));
  } else {
    frame_[0] = frame_[1] = frame_[2] = kSegBlank;
  }
  frame_[3] = kSegBlank;
}

void Vl700sDisplay::encodeFrame() {
  frame_[0] = frame_[1] = frame_[2] = frame_[3] = kSegBlank;
  frame_[4] = 0;
  frame_[5] = 0;

  if (display_.errorCode != 0) {
    encodeError();
  } else {
    encodeTemperature();
  }

  // Byte 4 flags: indicate active heating with the up arrow.
  if (display_.heating) frame_[4] |= kFlagArrowUp;

  // Byte 5 flags: indicator lights.
  if (display_.heating) frame_[5] |= kFlagHeatLight;
  if (display_.pump1On) frame_[5] |= kFlagJetsLight;
  if (display_.pump2On) frame_[5] |= kFlagBlowerLight;
}

void Vl700sDisplay::loop() {
  uint32_t nowMs = millis();
  if ((uint32_t)(nowMs - lastBlinkMs_) >= 400) {
    lastBlinkMs_ = nowMs;
    blinkOn_ = !blinkOn_;
  }

  uint32_t now = micros();
  if ((uint32_t)(now - lastFrameUs_) < kFrameIntervalUs) {
    return;  // maintain the frame cadence
  }
  lastFrameUs_ = now;

  encodeFrame();
  transmitFrame();
}

void Vl700sDisplay::transmitFrame() {
  uint8_t buttonByte = 0;

  for (uint8_t bit = 0; bit < kFrameBits; bit++) {
    uint8_t byteIdx = bit >> 3;       // 0..5
    uint8_t bitIdx = bit & 0x7;       // 0..7, LSB first
    uint8_t out = (frame_[byteIdx] >> bitIdx) & 0x1;

    digitalWrite(displayDataPin_, out);

    // Clock high half-period; data is valid for the panel to latch.
    digitalWrite(clockPin_, HIGH);
    delayMicroseconds(kClockHalfUs);

    // The panel returns the button code on the Button Data line during byte 5.
    // Sample mid-clock and accumulate LSB first.
    if (byteIdx == kFrameBytes - 1) {
      if (digitalRead(buttonDataPin_)) {
        buttonByte |= (uint8_t)(1u << bitIdx);
      }
    }

    digitalWrite(clockPin_, LOW);
    delayMicroseconds(kClockHalfUs);
  }

  // Idle the data line between frames.
  digitalWrite(displayDataPin_, LOW);

  // Edge-detect: only fire on a new press.
  SpaButton b = decodeButton(buttonByte);
  if (b != SpaButton::None && b != lastButton_ && onButton_) {
    onButton_(b);
  }
  lastButton_ = b;
}

SpaButton Vl700sDisplay::decodeButton(uint8_t code) const {
  switch (code & kBtnMask) {
    case kBtnTempUp:   return SpaButton::TempUp;
    case kBtnTempDown: return SpaButton::TempDown;
    case kBtnJets:     return SpaButton::Pump1;    // "Jets" pump
    case kBtnBlower:   return SpaButton::Pump3;    // "Blower"
    case kBtnLight:    return SpaButton::Light;
    default:           return SpaButton::None;
  }
}
