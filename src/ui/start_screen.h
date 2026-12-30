// isochron – start screen
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// After power-on: the isochron logo in the upper 128 x 50 area and the bottom line
// (version and calibration status) for 1000 ms, then the main screen follows. With
// the screen buffer self-test, a full-frame pattern follows for 500 ms.
#pragma once
#include <stdint.h>
#include "ui/gfx.h"

namespace tt {

enum class CalStatus {
  kOk,          // calibration record found, CV scale measured
  kCvDefault,   // record found, but no CV scale stored (default used)
  kNone,        // no valid record, default values for everything ("NOT CALIBRATED")
};

namespace start_screen {
constexpr uint32_t kDoneMs = 1000;
constexpr uint32_t kSelfTestMs = 500;  // full-frame pattern after the start screen
constexpr int kAreaH = 50;      // upper area for the logo
constexpr int kStripY = 50;     // bottom strip: rows 50..63 (14 px)
constexpr int kLineY = 53;      // 7 px text centred in the strip: 3 px above, 4 px below
}  // namespace start_screen

// The bottom line for this version and status. Picks the longest wording that
// fits the 128 px display on one line.
const char *StartLine(char *buf, int size, const char *version, CalStatus cal);

// Draws the start screen as it looks ms after power-on. self_test: screen
// buffer self-test (every pixel of the frame written from a stored pattern).
// mode: in Master Clock and BPM Monitor the function ("Master Clock Mode"), in the larger
// type between the logo (6 px higher then) and the bottom line; nullptr in Full.
void DrawStartScreen(Gfx &g, uint32_t ms, const char *version, CalStatus cal,
                     bool self_test = false, const char *mode = nullptr);

inline bool StartScreenDone(uint32_t ms, bool self_test = false) {
  return ms >= start_screen::kDoneMs + (self_test ? start_screen::kSelfTestMs : 0);
}

}  // namespace tt
