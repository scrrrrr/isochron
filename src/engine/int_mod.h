// isochron – internal modulators Int 1–4
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Four built-in modulation sources that run in time with the clock: LFOs,
// ramps and randomness. They are available in all routing lists as the sources 'Int 1'
// to 'Int 4', just like a CV input.
//
// Each modulator delivers a voltage between −5 V and +5 V, i.e. bipolar
// around 0 V. With Amount 100 % it sweeps a setting across its
// whole range downwards and upwards.
//
// The modulators are tied to the position in the bar: after a reset (or at the end
// of a loop) they start again from the beginning. The randomness repeats too,
// because it is calculated from a fixed starting value (seed).
#pragma once
#include <stdint.h>

namespace tt {

static constexpr int kNumIntMods = 4;

// Curve shape of a modulator.
enum class IntModType : uint8_t {
  kSine,           // sine, starts at 0 V and rises
  kTriangle,       // triangle from −5 V to +5 V and back
  kRampUp,         // ramp from −5 V to +5 V
  kRampDown,       // ramp from +5 V to −5 V
  kSquare,         // first half +5 V, second half −5 V
  kSteppedRandom,  // new random value at the start of each period
  kSmoothRandom,   // randomness that glides smoothly from value to value
  kCount
};

// Selectable periods in bars (System › Modulators › Rate).
struct IntModRate {
  uint8_t bars_num;  // bars as a fraction: numerator ...
  uint8_t bars_den;  // ... and denominator
  const char* label;
};

static constexpr IntModRate kIntModRates[] = {
    {1, 4, "1/4 bar"}, {1, 2, "1/2 bar"}, {1, 1, "1 bar"},   {2, 1, "2 bars"},
    {3, 1, "3 bars"},  {4, 1, "4 bars"},  {6, 1, "6 bars"},  {8, 1, "8 bars"},
    {12, 1, "12 bars"}, {16, 1, "16 bars"}, {24, 1, "24 bars"}, {32, 1, "32 bars"},
    {64, 1, "64 bars"},
};
static constexpr int kNumIntModRates = sizeof(kIntModRates) / sizeof(kIntModRates[0]);

// Settings of one modulator. Saved with the bank.
struct IntModConfig {
  IntModType type = IntModType::kSine;
  uint8_t rate    = 2;  // index into kIntModRates, default '1 bar'
  uint8_t phase   = 0;  // 0–100 %: shifts the starting point of the curve
  uint8_t seed    = 0;  // 0–255: starting value for the randomness
};

// Voltage of a modulator at a position in the bar.
// bars = bars since the last reset, with fractional part.
float IntModVolts(const IntModConfig& config, float bars);

// Returns the period in bars for a rate index.
float IntModPeriodBars(uint8_t rate);

const char* NameOf(IntModType type);

}  // namespace tt
