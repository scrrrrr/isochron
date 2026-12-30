// isochron – internal modulators Int 1–4
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/int_mod.h"
#include <math.h>

namespace tt {

namespace {

constexpr float kPeakVolts = 5.0f;
constexpr float kTwoPi     = 6.28318531f;

// Random value between −1 and +1 for period n. The same seed and the same
// period always give the same value, so the randomness repeats exactly after
// a reset.
float RandomForCycle(uint8_t seed, int32_t cycle) {
  uint32_t x = static_cast<uint32_t>(cycle) * 0x9E3779B9u + seed * 0x85EBCA6Bu + 1u;
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return (x >> 8) / 8388607.5f - 1.0f;
}

constexpr const char* kTypeNames[] = {"Sine",   "Triangle", "Ramp Up",    "Ramp Down",
                                      "Square", "S&H Rand", "Smooth Rand"};
static_assert(sizeof(kTypeNames) / sizeof(kTypeNames[0]) == static_cast<int>(IntModType::kCount),
              "kTypeNames does not match IntModType");

}  // namespace

float IntModPeriodBars(uint8_t rate) {
  if (rate >= kNumIntModRates) rate = kNumIntModRates - 1;
  return static_cast<float>(kIntModRates[rate].bars_num) / kIntModRates[rate].bars_den;
}

float IntModVolts(const IntModConfig& config, float bars) {
  // Where are we in the period? cycle = which period, frac = 0..1 within it.
  const float t     = bars / IntModPeriodBars(config.rate) + config.phase / 100.0f;
  const float whole = floorf(t);
  const int32_t cycle = static_cast<int32_t>(whole);
  const float frac  = t - whole;

  float v = 0.0f;  // −1 to +1
  switch (config.type) {
    case IntModType::kSine:          v = sinf(kTwoPi * frac); break;
    case IntModType::kTriangle:      v = 1.0f - 4.0f * fabsf(frac - 0.5f); break;
    case IntModType::kRampUp:        v = -1.0f + 2.0f * frac; break;
    case IntModType::kRampDown:      v = 1.0f - 2.0f * frac; break;
    case IntModType::kSquare:        v = frac < 0.5f ? 1.0f : -1.0f; break;
    case IntModType::kSteppedRandom: v = RandomForCycle(config.seed, cycle); break;
    case IntModType::kSmoothRandom: {
      // Glide smoothly from this period's value to the next one's (cosine curve).
      const float a = RandomForCycle(config.seed, cycle);
      const float b = RandomForCycle(config.seed, cycle + 1);
      const float k = 0.5f - 0.5f * cosf(kTwoPi * 0.5f * frac);
      v             = a + (b - a) * k;
      break;
    }
    case IntModType::kCount: break;
  }
  return v * kPeakVolts;
}

const char* NameOf(IntModType type) { return kTypeNames[static_cast<int>(type)]; }

}  // namespace tt
