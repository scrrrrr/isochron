// isochron – screen saver against OLED burn-in
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Rules:
// - After Screen Saver (10–60 min, default 30) without a touch, and without an external
//   start or stop of the clock, the display goes dark and shows Beat Scan.
// - Any control ends it at once. That first touch only wakes; it changes nothing
//   (Start/Pause and Stop act all the same, see main.cpp).
// - An external start or stop counts like a touch: the time starts again.
//
// Beat Scan: a circle 8 pixels across lights up for 200 ms on every beat, at 20 % of the
// set Contrast; filled at the first beat of a bar, drawn as a ring otherwise. Each beat it
// moves one pixel to the right; at the right edge it starts again on the left one pixel
// lower, after the bottom row again at the top left. The place is kept while the module is
// on. With the clock stopped the display stays dark.
#pragma once
#include <stdint.h>

namespace tt {

class ScreenSaver {
public:
  void Configure(uint32_t saver_ms) { saver_ms_ = saver_ms; }
  void Reset(uint32_t now) { anchor_ = now; }
  // A control was used. Returns true if it should be ignored because it only woke the
  // display (the screen saver was on).
  bool OnControl(uint32_t now) {
    const bool was = saving(now);
    anchor_ = now;
    return was;
  }
  // The clock started or stopped from outside (or anything else that counts as a touch).
  void OnClockEvent(uint32_t now) { anchor_ = now; }
  bool saving(uint32_t now) const { return saver_ms_ && (int32_t)(now - anchor_) >= (int32_t)saver_ms_; }

private:
  uint32_t saver_ms_ = 30ul * 60 * 1000;
  uint32_t anchor_ = 0;  // last touch, start or stop
};

// The moving circle of Beat Scan.
class BeatScan {
public:
  static constexpr int kSize = 8;                // circle: 8 × 8 pixels
  static constexpr int kMaxX = 128 - kSize;      // 0 … 120
  static constexpr int kMaxY = 64 - kSize;       // 0 … 56

  int x() const { return x_; }
  int y() const { return y_; }
  // One pixel on: right, then the next row from the left, then the top left again.
  void Advance() {
    if (++x_ > kMaxX) {
      x_ = 0;
      if (++y_ > kMaxY) y_ = 0;
    }
  }
  // Clears the 128 × 64 image (8 pages of 128 columns, bit 0 = top row of a page) and
  // draws the circle at its place.
  void Draw(uint8_t *frame, bool filled) const;
  // Where the circle lies: pages p0..p1 and 16-column blocks b0..b1.
  void Box(uint8_t &p0, uint8_t &p1, uint8_t &b0, uint8_t &b1) const {
    p0 = (uint8_t)(y_ / 8);
    p1 = (uint8_t)((y_ + kSize - 1) / 8);
    b0 = (uint8_t)(x_ / 16);
    b1 = (uint8_t)((x_ + kSize - 1) / 16);
  }

private:
  uint8_t x_ = 0, y_ = 0;
};

}  // namespace tt
