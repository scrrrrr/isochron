// isochron – fast functions for the gliding shapes
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The forms are refreshed up to 16 000 times a second in the edge interrupt, so they
// must be cheap. Single precision is plenty for a 16-bit DAC; cos comes from a table of
// 1024 steps with linear interpolation (largest error of cos about 4.7e-6, so at most
// 2.4e-6 of a shape's full height: about 12 uV on a 5 V sine, under 0.1 DAC step).
#pragma once
#include <math.h>
#include <stdint.h>

namespace tt {

static constexpr int kCosTabSize = 1024;
extern const float kCosTab[kCosTabSize + 1];

// cos(2 pi u) for u in turns (any value; wraps around).
inline float CosTurn(float u) {
  u -= floorf(u);
  const float f = u * kCosTabSize;
  int i = (int)f;
  if (i >= kCosTabSize) i = kCosTabSize - 1;
  const float a = f - (float)i;
  return kCosTab[i] + (kCosTab[i + 1] - kCosTab[i]) * a;
}
// sin(2 pi u)
inline float SinTurn(float u) { return CosTurn(u - 0.25f); }

}  // namespace tt
