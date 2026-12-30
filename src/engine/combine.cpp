// isochron – Combine: combining an output with a second source
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/combine.h"

namespace tt {

namespace {

constexpr float kOnThreshold = 0.5f;

bool On(float v) { return v >= kOnThreshold; }
float FromBool(bool b) { return b ? 1.0f : 0.0f; }
float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

uint16_t ToBits(float v) { return static_cast<uint16_t>(Clamp01(v) * 65535.0f + 0.5f); }
float FromBits(uint16_t b) { return b / 65535.0f; }

constexpr const char* kNames[] = {
    "Off", "Mix",    "Multiply", "Add",     "Subtract", "Min",    "Max",
    "Hold", "S&H",   "Mask",     "NOT",     "OR",       "XOR",    "AND",
    "Bit OR", "Bit XOR", "Bit AND", "Reseed", "Latch",
};
static_assert(sizeof(kNames) / sizeof(kNames[0]) == static_cast<int>(CombineOp::kCount),
              "kNames does not match CombineOp");

}  // namespace

const char* NameOf(CombineOp op) { return kNames[static_cast<int>(op)]; }

float Combiner::Process(CombineOp op, float a, float b, float amount) {
  a = Clamp01(a);
  b = Clamp01(b);

  // Detect an edge of B: B was off and is now on.
  const bool b_on     = On(b);
  const bool b_rising = b_on && !prev_b_on_;
  prev_b_on_          = b_on;

  float result = a;
  switch (op) {
    case CombineOp::kOff:        return a;
    case CombineOp::kMix:        result = b; break;  // Amount turns this into the crossfade
    case CombineOp::kMultiply:   result = a * b; break;
    case CombineOp::kAdd:        result = Clamp01(a + b); break;
    case CombineOp::kSubtract:   result = Clamp01(a - b); break;
    case CombineOp::kMin:        result = a < b ? a : b; break;
    case CombineOp::kMax:        result = a > b ? a : b; break;
    case CombineOp::kHold:
      if (b_rising) held_ = a;
      result = b_on ? held_ : a;
      break;
    case CombineOp::kSampleHold:
      if (b_rising) held_ = a;
      result = held_;
      break;
    case CombineOp::kMask:       result = b_on ? a : 0.0f; break;
    case CombineOp::kNot:        result = b_on ? 1.0f - a : a; break;
    case CombineOp::kOr:         result = FromBool(On(a) || b_on); break;
    case CombineOp::kXor:        result = FromBool(On(a) != b_on); break;
    case CombineOp::kAnd:        result = FromBool(On(a) && b_on); break;
    case CombineOp::kBitOr:      result = FromBits(ToBits(a) | ToBits(b)); break;
    case CombineOp::kBitXor:     result = FromBits(ToBits(a) ^ ToBits(b)); break;
    case CombineOp::kBitAnd:     result = FromBits(ToBits(a) & ToBits(b)); break;
    case CombineOp::kReseed:
      if (b_rising) reseed_ = true;
      return a;  // the signal itself stays unchanged
    case CombineOp::kLatch:
      if (b_rising) latched_on_ = !latched_on_;
      result = latched_on_ ? a : 0.0f;
      break;
    case CombineOp::kCount:      return a;
  }

  // Amount: 0 % = A only, 100 % = the result only, mixed in between.
  const float k = Clamp01(amount);
  return a + (result - a) * k;
}

bool Combiner::TakeReseed() {
  const bool r = reseed_;
  reseed_      = false;
  return r;
}

}  // namespace tt
