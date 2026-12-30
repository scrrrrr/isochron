// isochron – which jack is on which pin
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Maps jacks, buttons and encoders to the pins of the Teensy 4.0.
// If the module is mounted rotated by 180° (setting in the
// calibration), the controls are mirrored.
#pragma once
#include <stdint.h>

namespace tt {
namespace pins {

// Hard-wired: data line, DAC and display.
static constexpr uint8_t kSpiMosi = 11;
static constexpr uint8_t kSpiSck  = 13;
static constexpr uint8_t kDacCs   = 10;
static constexpr uint8_t kDacRst  = 9;
static constexpr uint8_t kOledDc  = 6;
static constexpr uint8_t kOledRst = 7;
static constexpr uint8_t kOledCs  = 8;

// CV inputs in the order CV1 to CV4 as on the front panel.
static constexpr uint8_t kCv[4]     = {19 /*A5*/, 18 /*A4*/, 20 /*A6*/, 17 /*A3*/};
static constexpr uint8_t kCvFlip[4] = {17, 20, 18, 19};

// Test points on the underside of the Teensy, for the oscilloscope.
static constexpr uint8_t kDebug1 = 24;
static constexpr uint8_t kDebug2 = 25;

// Pins of the controls and trigger inputs.
struct ControlPins {
  uint8_t tr[4];
  uint8_t but_left, but_right;  // the two push buttons, left and right of the panel
  uint8_t encL_a, encL_b, butL;
  uint8_t encR_a, encR_b, butR;
};

static constexpr ControlPins kNormal = {
  {0, 1, 2, 3},
  5, 4,
  22, 21, 23,
  16, 15, 14,
};

static constexpr ControlPins kFlipped = {
  {3, 2, 1, 0},
  4, 5,
  15, 16, 14,
  21, 22, 23,
};

extern ControlPins ctl;
// Selects the normal or the mirrored assignment.
void Init(bool flip_controls);

}
}
