// isochron – everything that is kept when the module is switched off
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/settings.h"
#include <string.h>
#include "engine/mod_runner.h"

namespace tt {

static_assert(kDivisions[kGlidingMinDivision].steps == 96 && kDivisions[kGlidingMinDivision].beats == 1,
              "kGlidingMinDivision must point at ×96");

void DefaultSettings(Settings &s) {
  s = Settings();
  DefaultOutputs(s.out);
  DefaultIntMods(s.intmod);
}

// Factory modulators: four different ones, so each is useful at once.
void DefaultIntMods(IntModConfig m[kNumIntMods]) {
  static constexpr IntModType kType[kNumIntMods] = {IntModType::kSine, IntModType::kTriangle,
                                                     IntModType::kSteppedRandom, IntModType::kSmoothRandom};
  static constexpr uint8_t kRate[kNumIntMods] = {2, 5, 1, 7};
  for (int i = 0; i < kNumIntMods; ++i) {
    m[i] = IntModConfig();
    m[i].type = kType[i];
    m[i].rate = kRate[i];
  }
}

namespace {
template <typename T> void Clamp(T &v, int lo, int hi) {
  if ((int)v < lo) v = (T)lo;
  if ((int)v > hi) v = (T)hi;
}
}  // namespace

void Sanitise(Settings &s) {
  s.reserved0 = 0;
  s.reserved1 = 0;
  s.reserved2 = 0;
  for (int n = 0; n < kNumOutputs; ++n) s.out[n].swing = SaneOutSwing(s.out[n].swing);
  for (OutputConfig &o : s.out) SanitiseRoutes(o);
  for (Route &r : s.global) SanitiseGlobalRoute(r);
  for (IntModConfig &m : s.intmod) {
    if ((int)m.type >= (int)IntModType::kCount) m.type = IntModType::kSine;
    Clamp(m.rate, 0, kNumIntModRates - 1);
    Clamp(m.phase, 0, 100);
  }
  ClockSettings &c = s.clock;
  Clamp(c.bpm, kMinBpm, kMaxBpm);
  if ((int)c.source > 1) c.source = ClockSource::kInt;
  Clamp(c.ppqn_index, 0, kNumPpqnValues - 1);
  Clamp(c.ratio_index, 0, kNumExtRatios - 1);
  if ((int)c.ext_start > 1) c.ext_start = kDefaultExtStart;
  Clamp(c.beats_per_bar, kMinBeatsPerBar, kMaxBeatsPerBar);
  if (c.swing != kSwingTriplet) Clamp(c.swing, kMinSwing, kMaxSwing);
  if (c.swing_grid >= kNumSwingGrids) c.swing_grid = kDefaultSwingGrid;
  if ((int)c.reset > 2) c.reset = ResetTiming::kNow;
  for (OutputConfig &o : s.out) {
    if ((int)o.mode > (int)OutputMode::kStep) o.mode = OutputMode::kClock;
    Clamp(o.division, 0, kNumDivisionSteps - 1);
    Clamp(o.phase, 0, 99);
    Clamp(o.width, 0, 100);
    Clamp(o.pulse_ms, 1, 100);
    Clamp(o.level, 0, 100);
    Clamp(o.offset, 0, 100);
    if ((int)o.range >= kNumRanges) o.range = OutRange::k0to5;
    Clamp(o.trig_source, 0, kNumTrigSources - 1);
    Clamp(o.trig_length, 0, kNumTrigLengths - 1);
    o.mute = o.mute ? true : false;
    Clamp(o.steps, 1, kMaxEuclidSteps);
    Clamp(o.hits, 0, o.steps);
    Clamp(o.rests, 0, MaxEuclidRests(o.steps));
    const int free_steps = o.steps - o.hits;
    Clamp(o.ghosts, 0, free_steps);
    Clamp(o.rotate, 0, o.steps + o.rests - 1);
    Clamp(o.probability, 0, 100);
    o.shape = ValidShape((int)o.shape);
    if (o.division < MinDivision(o.shape)) o.division = (uint8_t)MinDivision(o.shape);
    o.invert = o.invert ? true : false;
    Clamp(o.smooth, 0, 100);
    Clamp(o.ratchet, 1, kMaxRatchet);
    Clamp(o.spacing, kMinSpacing, kMaxSpacing);
    Clamp(o.humanise, 0, 100);
    Clamp(o.cohesion, 0, 100);
    o.reserved_c[0] = o.reserved_c[1] = o.reserved_c[2] = 0;
    Clamp(o.scale, 0, kNumScaleChoices - 1);
    Clamp(o.root, 0, 11);
  }
  Clamp(s.setup.close_s, 0, kMaxCloseS);
  if (s.setup.close_s == 1) s.setup.close_s = kMinCloseS;
  Clamp(s.rotate_first, 0, kNumOutputs - 1);
  Clamp(s.rotate_last, 0, kNumOutputs - 1);
  int clocks = 0;
  for (InputRole &r : s.tr_role) {
    bool ok = false;
    for (InputRole v : kV01Roles) ok |= r == v;
    if (!ok) r = InputRole::kMod;
    if (r == InputRole::kClock && ++clocks > 1) r = InputRole::kMod;
  }
  for (InputRole &r : s.cv_role) {
    bool ok = false;
    for (InputRole v : kCvRoles) ok |= r == v;
    if (!ok) r = InputRole::kMod;
  }
  if ((int)s.start_mode > 1) s.start_mode = kDefaultStartMode;
  SetupPrefs &p = s.setup;
  if (!ContrastValid(p.contrast)) p.contrast = kDefaultContrast;
  Clamp(p.saver_step, 0, kNumSaverSteps - 1);
  p.reserved_off = 0;
  p.hold_step = kDefaultHoldStep;  // 500 ms, no longer set in the menu
  Clamp(p.encoder_reversed, 0, 1);
  Clamp(p.push_bpm, 0, 1);
  for (uint16_t &u : p.user_scale) u &= 0x0FFF;
  Clamp(p.output_fill, 0, 1);
  Clamp(p.master_fill, 0, 1);
  Clamp(p.function, 0, 2);
  Clamp(p.mon_input, 0, kNumTrigIn - 1);
  Clamp(p.mon_ppqn, 0, kNumPpqnValues - 1);
  if (!ContrastValid(p.mon_contrast)) p.mon_contrast = kDefaultMonContrast;
  Clamp(p.mon_saver, 0, kNumSaverSteps - 1);
  p.reserved_mon = 0;
}

void RotateOutputs(OutputConfig out[kNumOutputs], int first, int last, int times) {
  if (first > last) { const int t = first; first = last; last = t; }
  const int span = last - first + 1;
  if (span < 2) return;
  int k = ((times % span) + span) % span;
  if (!k) return;
  OutputConfig tmp[kNumOutputs];
  for (int i = 0; i < span; ++i) tmp[(i + k) % span] = out[first + i];
  for (int i = 0; i < span; ++i) {
    const bool mute = out[first + i].mute;
    out[first + i] = tmp[i];
    out[first + i].mute = mute;
  }
}

int ClaimClockRole(Settings &s, int n) {
  int changed = -1;
  if (s.tr_role[n] != InputRole::kClock) return -1;
  for (int i = 0; i < kNumTrigIn; ++i) {
    if (i != n && s.tr_role[i] == InputRole::kClock) {
      s.tr_role[i] = InputRole::kMod;
      changed = i;
    }
  }
  return changed;
}

uint16_t SettingsChecksum(const Settings &s) {
  const uint8_t *b = reinterpret_cast<const uint8_t *>(&s);
  uint16_t c = 0x1D0F;
  for (size_t i = 0; i < sizeof(Settings); ++i) {
    c ^= (uint16_t)b[i] << 8;
    for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
  }
  return c;
}

}  // namespace tt
