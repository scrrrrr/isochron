// isochron – global swing
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The global swing (System › Clock › Swing) delays every second semiquaver
// of the bar, equally for all outputs. It acts in addition to the
// groove type that each output has of its own (e.g. Humanise).
//
// Given as usual on drum machines: 50 % = straight, 66.7 % = triplet swing,
// 75 % = maximum. The number says where within a pair of semiquavers the
// second semiquaver falls.
#pragma once

namespace tt {

static constexpr float kMinSwingPct     = 50.0f;
static constexpr float kMaxSwingPct     = 75.0f;
static constexpr float kDefaultSwingPct = 50.0f;

// Delay of the second semiquaver, in semiquaver steps.
// 52 % → 0.04 steps, 66.7 % → 0.33 steps, 75 % → 0.5 steps.
inline float SwingDelaySteps(float swing_pct) {
  if (swing_pct < kMinSwingPct) swing_pct = kMinSwingPct;
  if (swing_pct > kMaxSwingPct) swing_pct = kMaxSwingPct;
  return swing_pct / 100.0f * 2.0f - 1.0f;
}

// Is this semiquaver (0 = start of the bar) on a delayed position?
inline bool IsSwungSixteenth(int sixteenth) { return (sixteenth & 1) != 0; }

}  // namespace tt
