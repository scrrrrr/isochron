// isochron – modulation targets and their ranges
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/mod_params.h"
#include "engine/clock.h"  // kMinBpm, kMaxBpm
#include "engine/engine.h" // kNumTrigLengths, kNumRanges, kMaxEuclidSteps
#include "engine/presets.h" // kLastFactorySlot

namespace tt {

namespace {

constexpr ParamRange kOutputRanges[] = {
    {"Preset", 0, kNumPresets - 1, true},
    {"Mode", 0, kNumModes - 1, true},
    {"Division", 0, kNumDivisions - 1, true},
    {"Steps", 1, kMaxEuclidSteps, true},
    {"Hits", 0, kMaxEuclidSteps, true},
    {"Rests", 0, kMaxEuclidLength - 1, true},
    {"Ghosts", 0, kMaxEuclidSteps - 1, true},
    {"Rotate", 0, kMaxEuclidLength - 1, true},
    {"Length", 0, kNumTrigLengths - 1, true},
    {"Probability", 0, 100, false},
    {"Phase", 0, 99, false},
    {"Shape", 0, kNumShapes - 1, true},
    {"Width", 0, 100, false},
    {"Smooth", 0, 100, false},
    {"Level", 0, 100, false},
    {"Offset", 0, 100, false},
    {"Range", 0, kNumRanges - 1, true},
    {"Invert", 0, 1, true},
    {"Groove", 0, kNumGrooveTypes - 1, true},
    {"Groove Amt", 0, 100, false},
    {"Loop", 0, 256, true},
    {"Play", 1, 16, true},
    {"Rest", 0, 16, true},
    {"Loop Offset", 0, 255, true},
    {"Combine", 0, kNumCombineOps - 1, true},
    {"Source", 0, kNumCombineSources - 1, true},
    {"Comb. Amt", 0, 100, false},
    {"Scale", 0, kNumScales - 1, true},
    {"Root", 0, 11, true},
    {"Ratchet", 1, 8, true},
    {"Spacing", 10, 100, false},
    {"Humanise", 0, 100, false},
    {"Swing", 50, 75, false},
    {"Cohesion", 0, 100, false},
};
static_assert(sizeof(kOutputRanges) / sizeof(kOutputRanges[0]) ==
                  static_cast<int>(OutputParam::kCount),
              "kOutputRanges does not match OutputParam");

constexpr ParamRange kGlobalRanges[] = {
    {"BPM", kMinBpm, kMaxBpm, true},
    {"Multiplier", 0, 6, true},
    {"Density", -100, 100, false},
    {"Groove Amt", -100, 100, false},
    {"Preset", 0, kLastFactorySlot - 1, true},
    {"Rotate First", 0, 3, true},
    {"Rotate Last", 0, 3, true},
    {"Swing", 50, 75, false},
};
static_assert(sizeof(kGlobalRanges) / sizeof(kGlobalRanges[0]) ==
                  static_cast<int>(GlobalParam::kCount),
              "kGlobalRanges does not match GlobalParam");

constexpr const char* kTriggerNames[] = {"Reset", "Mute", "Hold", "Retrigger", "Sample", "Fill", "Ratchet"};
static_assert(sizeof(kTriggerNames) / sizeof(kTriggerNames[0]) ==
                  static_cast<int>(TriggerAction::kCount),
              "kTriggerNames does not match TriggerAction");

}  // namespace

const ParamRange& RangeOf(OutputParam p) { return kOutputRanges[static_cast<int>(p)]; }
const ParamRange& RangeOf(GlobalParam p) { return kGlobalRanges[static_cast<int>(p)]; }
const char* NameOf(TriggerAction a) { return kTriggerNames[static_cast<int>(a)]; }

bool TargetAvailable(OutputParam p) {
  switch (p) {
    case OutputParam::kMode: case OutputParam::kDivision: case OutputParam::kSteps:
    case OutputParam::kHits: case OutputParam::kRests: case OutputParam::kGhosts:
    case OutputParam::kRotate: case OutputParam::kLength: case OutputParam::kProbability:
    case OutputParam::kPhase: case OutputParam::kShape: case OutputParam::kWidth:
    case OutputParam::kSmooth: case OutputParam::kLevel: case OutputParam::kOffset:
    case OutputParam::kRange: case OutputParam::kInvert: case OutputParam::kRatchet:
    case OutputParam::kSpacing: case OutputParam::kHumanise:
    case OutputParam::kScale: case OutputParam::kRoot:
    case OutputParam::kSwing:
    case OutputParam::kCohesion:
      return true;
    default:
      return false;
  }
}

bool RhythmTarget(OutputParam p) {
  switch (p) {
    case OutputParam::kMode: case OutputParam::kDivision: case OutputParam::kSteps:
    case OutputParam::kHits: case OutputParam::kRests: case OutputParam::kGhosts:
    case OutputParam::kRotate: case OutputParam::kLength: case OutputParam::kPhase:
    case OutputParam::kShape: case OutputParam::kSwing:
      return true;
    default:
      return false;
  }
}

}  // namespace tt
