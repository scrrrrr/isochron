// isochron – modulation targets and their ranges
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// This lists which settings can be changed by CV, trigger or another
// output, and the range they lie in.
#pragma once
#include <stdint.h>
#include "engine/divisions.h"
#include "engine/output_timing.h"
#include "engine/scales.h"

namespace tt {

static constexpr int kNumDivisions      = kNumDivisionSteps;  // 53, see divisions.h
static constexpr int kNumModes          = kNumModeList;  // the Mode list (output_timing.h)
static constexpr int kNumShapes         = kNumWaveShapes;  // the Shape list (10)
static constexpr int kNumGrooveTypes    = 8;   // Off + 7
static constexpr int kNumCombineOps     = 19;  // Off + 18
static constexpr int kNumCombineSources = 8;   // Out 1-4, CV 1-4
static constexpr int kNumScales         = kNumScaleChoices;   // Off + 18 + User 1-3
static constexpr int kNumPresets        = 32;  // range of OutputParam::kPreset (keeps the enum order)

// Settings of an output that can be modulated.
// These are all rows of the Output list except 'Output' and the actions.
enum class OutputParam : uint8_t {
  kPreset,
  kMode,
  kDivision,
  kSteps,
  kHits,
  kRests,
  kGhosts,
  kRotate,
  kLength,
  kProbability,
  kPhase,
  kShape,
  kWidth,
  kSmooth,
  kLevel,
  kOffset,
  kRange,
  kInvert,
  kGroove,
  kGrooveAmount,
  kLoop,
  kLoopPlay,
  kLoopRest,
  kLoopOffset,
  kCombineOp,
  kCombineSource,
  kCombineAmount,
  kScale,
  kRoot,
  kRatchet,  // parts per step, 1 (Off) … 8; appended so stored targets keep their meaning
  kSpacing,  // Ratchet Spacing 10–100 %
  kHumanise, // Humanise 0 (Off) – 100 %
  kSwing,    // the output's own swing 50 (Off) – 75 %; not with Swing Global
  kCohesion, // Humanise Cohesion 0–100 %
  kCount  // not a setting, just the count
};

// Settings for the whole module (System › Modulation).
enum class GlobalParam : uint8_t {
  kBpm,          // tempo
  kMultiplier,   // tempo factor ÷4 to ×4
  kDensity,      // makes all outputs busier or sparser
  kGrooveAmount, // more or less groove on all outputs
  kPreset,       // selects a preset 01–56
  kRotateFirst,  // first output to be rotated
  kRotateLast,   // last output to be rotated
  kSwing,        // global swing 50–75 % (System › Clock › Swing)
  kCount
};

// Global targets offered, in the order of the Target row. Groove Amt follows with the
// groove types. Preset is no longer offered: a stored connection to it is dropped
// (GlobalTargetOffered).
static constexpr GlobalParam kGlobalTargets[] = {GlobalParam::kBpm,     GlobalParam::kMultiplier,
                                                 GlobalParam::kSwing,   GlobalParam::kDensity,
                                                 GlobalParam::kRotateFirst, GlobalParam::kRotateLast};
static constexpr int kNumGlobalTargets = sizeof(kGlobalTargets) / sizeof(kGlobalTargets[0]);
inline bool GlobalTargetOffered(int t) {
  for (GlobalParam p : kGlobalTargets) if ((int)p == t) return true;
  return false;
}
// Multiplier (index 0–6, ×1 = 3): the tempo times num / den.
struct TempoFactor { uint8_t num, den; const char *label; };
static constexpr TempoFactor kTempoFactors[] = {{1, 4, "\xC3\xB7" "4"}, {1, 3, "\xC3\xB7" "3"}, {1, 2, "\xC3\xB7" "2"},
                                                {1, 1, "\xC3\x97" "1"}, {2, 1, "\xC3\x97" "2"}, {3, 1, "\xC3\x97" "3"},
                                                {4, 1, "\xC3\x97" "4"}};
static constexpr int kTempoFactorX1 = 3;
static constexpr int kNumTempoFactors = sizeof(kTempoFactors) / sizeof(kTempoFactors[0]);

// What a trigger or gate can do to an output.
enum class TriggerAction : uint8_t {
  kReset,      // output jumps to step 1
  kMute,       // each trigger mutes or unmutes
  kHold,       // output freezes while the gate is high
  kRetrigger,  // waveform or envelope restarts
  kSample,     // new random value for S&H
  kFill,       // all steps play while the gate is high
  kRatchet,    // steps are played with the Ratchet count while the gate is high
  kCount
};
// Time-critical actions take a TR input only: Retrigger and Sample act at the very
// moment of the edge. The others also accept CV1–CV4.
inline bool ActionNeedsTr(TriggerAction a) { return a == TriggerAction::kRetrigger || a == TriggerAction::kSample; }

// Range of a setting.
struct ParamRange {
  const char* name;  // name on the display
  int16_t min;
  int16_t max;
  bool stepped;  // true: whole steps only (e.g. Shape), false: continuous (e.g. Width)
};

// Returns the range of a setting. Mode and Shape count in menu order; Division
// counts from slow to fast here, so more voltage gives a faster output (see ModRunner);
// Length is the index of the Length list.
const ParamRange& RangeOf(OutputParam p);

// Targets that exist in this version: the settings of the Output list except Output,
// Source and the Width in ms of Start, Stop and Bar Trigger.
bool TargetAvailable(OutputParam p);
// Targets that change the rhythm: a new connection takes on new values only at the
// output's next step (Hold Step), all others follow the voltage (Hold Track).
bool RhythmTarget(OutputParam p);
const ParamRange& RangeOf(GlobalParam p);
const char* NameOf(TriggerAction a);

}  // namespace tt
