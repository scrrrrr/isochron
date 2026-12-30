// isochron – tap tempo
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Main screen: hold the left encoder until "TAP" appears, then click four times;
// after the fourth click, or a 2 s pause, the tempo is taken on. A Tap input
// works the same way: every trigger is a tap.
#pragma once
#include <stdint.h>
#include "engine/clock.h"  // kMaxBpm

namespace tt {

class TapTempo {
public:
  static constexpr int kTaps = 4;
  static constexpr uint32_t kTimeoutMs = 2000;

  void Reset() { n_ = 0; }
  // A tap at time ms. Returns the tempo (BPM, 10–340) once four taps are in,
  // otherwise 0.
  int Tap(uint32_t ms) {
    if (n_ > 0 && ms - t_[n_ - 1] > kTimeoutMs) n_ = 0;  // a long pause starts afresh
    if (n_ < kTaps) t_[n_++] = ms;
    if (n_ < kTaps) return 0;
    const int bpm = Result();
    n_ = 0;
    return bpm;
  }
  // After a pause of 2 s: the tempo from the taps so far (at least two), else 0.
  int Timeout(uint32_t ms) {
    if (n_ == 0 || ms - t_[n_ - 1] < kTimeoutMs) return 0;
    const int bpm = n_ >= 2 ? Result() : 0;
    n_ = 0;
    return bpm;
  }
  int count() const { return n_; }

private:
  int Result() const {
    const uint32_t span = t_[n_ - 1] - t_[0];
    if (span == 0) return 0;
    const uint32_t avg_x10 = span * 10 / (uint32_t)(n_ - 1);  // ms ×10 per beat
    int bpm = (int)((600000u + avg_x10 / 2) / avg_x10);
    if (bpm < 10) bpm = 10;
    if (bpm > kMaxBpm) bpm = kMaxBpm;
    return bpm;
  }
  uint32_t t_[kTaps] = {};
  int n_ = 0;
};

}  // namespace tt
