// isochron – Combine: combining an output with a second source
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Combine takes the signal of its own output (A) and a second source (B),
// i.e. another output or a CV input, and calculates the
// new output signal from them. This happens before the quantiser.
//
// All values lie between 0 (bottom of the range) and 1 (top
// of the range). For the logic operations, anything from 0.5 counts as 'on'.
// 'Amount' crossfades between the unchanged signal A (0 %) and the
// result of the operation (100 %).
#pragma once
#include <stdint.h>

namespace tt {

enum class CombineOp : uint8_t {
  kOff,
  kMix,       // crossfade from A to B; Amount sets the ratio
  kMultiply,  // A × B, e.g. an LFO as the level for triggers
  kAdd,       // A + B, limited at the top
  kSubtract,  // A − B, limited at the bottom
  kMin,       // the smaller value
  kMax,       // the larger value
  kHold,      // while B is on, A stays at its value from the moment B switched on
  kSampleHold,// each time B switches on, A is sampled and held
  kMask,      // A only passes while B is on
  kNot,       // while B is on, A is inverted
  kOr,        // on if A or B is on
  kXor,       // on if exactly one of the two is on
  kAnd,       // on if both are on
  kBitOr,     // bitwise OR of the 16-bit values, gives rhythmic steps
  kBitXor,    // bitwise exclusive OR
  kBitAnd,    // bitwise AND
  kReseed,    // A stays the same; each time B switches on, the randomness restarts
  kLatch,     // each time B switches on, A is passed through or muted again
  kCount
};

class Combiner {
 public:
  // Calculates one value. a and b lie between 0 and 1, as does amount.
  float Process(CombineOp op, float a, float b, float amount);

  // Checks whether B has triggered a restart of the randomness since the
  // last call (Reseed only). The flag is cleared afterwards.
  bool TakeReseed();

  void Reset() { *this = Combiner(); }

 private:
  bool prev_b_on_ = false;
  bool latched_on_ = false;
  float held_     = 0.0f;
  bool reseed_    = false;
};

const char* NameOf(CombineOp op);

}  // namespace tt
