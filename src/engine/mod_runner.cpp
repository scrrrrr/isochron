// isochron – modulation of the outputs Copyright (C) 2026
// alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/mod_runner.h"
#include <math.h>

namespace tt {

namespace {

inline int Clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

bool ValidRoute(const Route &r) {
  if (r.source == ModSource::kOff || !ModSourceOffered(r.source)) return false;
  if (r.kind == TargetKind::kTrigger)
    return r.target < (uint8_t)TriggerAction::kCount && r.source <= ModSource::kTr4 &&
           !(ActionNeedsTr((TriggerAction)r.target) && r.source >= ModSource::kCv1 && r.source <= ModSource::kCv4);
  return r.kind == TargetKind::kParam && r.target < (uint8_t)OutputParam::kCount &&
         TargetAvailable((OutputParam)r.target);
}

}  // namespace

uint8_t ModRunner::Steady(int n, OutputParam p, float v, int hi) {
  return (uint8_t)Clampi((int)StepWithHysteresis(v, steady_[n][(int)p]), 0, hi);
}

void ModRunner::Reset() {
  m_.Reset();
  for (auto &o : steady_)
    for (int16_t &v : o) v = INT16_MIN;
  for (uint32_t &s : last_steps_) s = 0;
  for (int16_t &v : gsteady_) v = INT16_MIN;
  last_bar_ = -1;
  last_beat_ = -1;
  primed_ = false;
}

void ModRunner::Tick(const OutputConfig base[kNumOutputs], const ModFrame &f, float dt,
                     OutputConfig eff[kNumOutputs]) {
  // Hold Step and Hold Bar: the output began a step, a new bar began.
  for (int n = 0; n < kNumOutputs; ++n) {
    if (primed_ && f.steps[n] != last_steps_[n]) m_.NotifyStep(n);
    last_steps_[n] = f.steps[n];
  }
  if (primed_ && f.bar >= 0 && f.bar != last_bar_) m_.NotifyBar();
  last_bar_ = f.bar;
  if (primed_ && f.beat >= 0 && f.beat != last_beat_) m_.NotifyBeat();
  last_beat_ = f.beat;
  primed_ = true;

  ModConfig cfg{};
  for (int n = 0; n < kNumOutputs; ++n)
    for (int i = 0; i < kMaxRoutesPerOutput; ++i) {
      const Route &r = base[n].mod[i];
      if (ValidRoute(r) && r.kind == TargetKind::kParam) cfg.output[n][i] = r;
    }
  if (global_)
    for (int i = 0; i < kMaxGlobalRoutes; ++i) {
      Route r = global_[i];
      SanitiseGlobalRoute(r);
      cfg.global[i] = r;
    }
  ModInputs in;
  for (int i = 0; i < kNumCvIn; ++i) in.cv_volts[i] = f.cv_volts[i];
  for (int i = 0; i < kNumTrigIn; ++i) in.tr_gate[i] = f.tr_gate[i];
  for (int i = 0; i < kNumOutputs; ++i) in.out_volts[i] = f.out_volts[i];
  for (int i = 0; i < kNumIntMods; ++i) in.int_volts[i] = f.int_volts[i];
  m_.Tick(cfg, in, dt);

  for (int n = 0; n < kNumOutputs; ++n) {
    const OutputConfig &b = base[n];
    OutputConfig &e = eff[n];
    e = b;
    auto V = [&](OutputParam p, float v, int steps = 0) { return m_.Value(n, p, v, steps); };
    e.mode = kModeList[Clampi((int)V(OutputParam::kMode, ModeListIndex(b.mode)), 0, kNumModeList - 1)];
    e.shape = kShapeList[Clampi((int)V(OutputParam::kShape, ShapeIndex(b.shape)), 0, kNumWaveShapes - 1)];
    // Division: 1 V per octave: +1 V twice as fast. The nearest entry of the list, by
    // its place between its neighbours (with a margin, so a voltage between two entries
    // does not flicker).
    {
      const int top = kNumDivisionSteps - 1;
      int d = b.division;
      if (m_.IsModulated(n, OutputParam::kDivision)) {
        const float want = log2f((float)kDivisions[b.division].steps / kDivisions[b.division].beats) +
                           m_.Delta(n, OutputParam::kDivision);
        auto lr = [](int i) { return log2f((float)kDivisions[i].steps / kDivisions[i].beats); };
        float pos;
        if (want >= lr(0)) {
          pos = 0;
        } else if (want <= lr(top)) {
          pos = (float)top;
        } else {
          int i = 0;
          while (i < top - 1 && want < lr(i + 1)) ++i;
          pos = i + (lr(i) - want) / (lr(i) - lr(i + 1));
        }
        d = (int)StepWithHysteresis(pos, steady_[n][(int)OutputParam::kDivision]);
      } else {
        steady_[n][(int)OutputParam::kDivision] = INT16_MIN;
      }
      e.division = (uint8_t)Clampi(d, MinDivision(e.shape), top);
    }
    // Euclid: Steps first, then what depends on it.
    e.steps = (uint8_t)Clampi((int)V(OutputParam::kSteps, b.steps), 1, kMaxEuclidSteps);
    e.rests = (uint8_t)Clampi((int)V(OutputParam::kRests, b.rests), 0, MaxEuclidRests(e.steps));
    e.hits = (uint8_t)Clampi((int)V(OutputParam::kHits, b.hits, e.steps), 0, e.steps);
    e.ghosts = (uint8_t)Clampi((int)V(OutputParam::kGhosts, b.ghosts), 0, e.steps - e.hits);
    {
      const int len = e.steps + e.rests;
      const int r = (int)V(OutputParam::kRotate, b.rotate % len, len);
      e.rotate = (uint8_t)(((r % len) + len) % len);
    }
    e.trig_length = (uint8_t)Clampi((int)V(OutputParam::kLength, b.trig_length), 0, kNumTrigLengths - 1);
    e.probability = Steady(n, OutputParam::kProbability, V(OutputParam::kProbability, b.probability), 100);
    e.phase = Steady(n, OutputParam::kPhase, V(OutputParam::kPhase, b.phase), 99);
    e.width = Steady(n, OutputParam::kWidth, V(OutputParam::kWidth, b.width), 100);
    e.smooth = Steady(n, OutputParam::kSmooth, V(OutputParam::kSmooth, b.smooth), 100);
    e.level = Steady(n, OutputParam::kLevel, V(OutputParam::kLevel, b.level), 100);
    e.offset = Steady(n, OutputParam::kOffset, V(OutputParam::kOffset, b.offset), 100);
    e.range = kRangeList[Clampi((int)V(OutputParam::kRange, RangeIndex(b.range)), 0, kNumRanges - 1)];
    e.invert = V(OutputParam::kInvert, b.invert ? 1 : 0) >= 0.5f;
    e.ratchet = (uint8_t)Clampi((int)V(OutputParam::kRatchet, b.ratchet), 1, kMaxRatchet);
    e.spacing = Steady(n, OutputParam::kSpacing, V(OutputParam::kSpacing, b.spacing), kMaxSpacing);
    e.humanise = Steady(n, OutputParam::kHumanise, V(OutputParam::kHumanise, b.humanise), 100);
    e.cohesion = Steady(n, OutputParam::kCohesion, V(OutputParam::kCohesion, b.cohesion), 100);
    if (b.swing != kOutSwingGlobal && m_.IsModulated(n, OutputParam::kSwing)) {
      const int sw = Steady(n, OutputParam::kSwing, V(OutputParam::kSwing, SwingValue(b.swing)), kMaxSwing);
      e.swing = (uint8_t)(sw < kOutSwingOff ? kOutSwingOff : sw);
    } else {
      steady_[n][(int)OutputParam::kSwing] = INT16_MIN;
    }
    if (e.spacing < kMinSpacing) e.spacing = kMinSpacing;
    e.scale = (uint8_t)Clampi((int)V(OutputParam::kScale, b.scale), 0, kNumScaleChoices - 1);
    e.root = (uint8_t)Clampi((int)V(OutputParam::kRoot, b.root), 0, 11);
  }
}

int GlobalEff::Tempo() const {
  const TempoFactor &f = kTempoFactors[Clampi(factor, 0, (int)(sizeof kTempoFactors / sizeof kTempoFactors[0]) - 1)];
  return Clampi((bpm * f.num + f.den / 2) / f.den, kMinBpm, kMaxBpm);
}

void ModRunner::Tick(const Settings &s, const ModFrame &f, float dt, OutputConfig eff[kNumOutputs], GlobalEff &g) {
  global_ = s.global;
  Tick(s.out, f, dt, eff);
  global_ = nullptr;
  g = GlobalEff();
  for (const Route &r : s.global)
    if (r.source != ModSource::kOff && GlobalTargetOffered(r.target)) g.active |= (uint8_t)(1u << r.target);
  auto G = [&](GlobalParam p, float base, int lo, int hi) {
    const float v = m_.GlobalValue(p, base);
    if (!(g.active & (1u << (int)p))) {
      gsteady_[(int)p] = INT16_MIN;
      return (int)base;
    }
    return Clampi((int)StepWithHysteresis(v, gsteady_[(int)p]), lo, hi);
  };
  g.bpm = m_.Bpm(s.clock.bpm);
  g.factor = G(GlobalParam::kMultiplier, kTempoFactorX1, 0, kNumTempoFactors - 1);
  g.swing = g.active & (1u << (int)GlobalParam::kSwing) ? G(GlobalParam::kSwing, SwingValue(s.clock.swing), kMinSwing, kMaxSwing)
                                                        : G(GlobalParam::kSwing, s.clock.swing, kMinSwing, kMaxSwing);
  g.density = G(GlobalParam::kDensity, 0, -100, 100);
  g.rotate_first = G(GlobalParam::kRotateFirst, s.rotate_first, 0, kNumOutputs - 1);
  g.rotate_last = G(GlobalParam::kRotateLast, s.rotate_last, 0, kNumOutputs - 1);
  // Density: busier or sparser everywhere – Probability and, with Euclidean, the Hits.
  if (g.density)
    for (int n = 0; n < kNumOutputs; ++n) {
      OutputConfig &e = eff[n];
      e.probability = (uint8_t)Clampi(e.probability + g.density, 0, 100);
      if (e.mode == OutputMode::kEuclid) {
        const int add = (g.density * e.steps + (g.density > 0 ? 50 : -50)) / 100;
        e.hits = (uint8_t)Clampi(e.hits + add, 0, e.steps);
        if (e.ghosts > e.steps - e.hits) e.ghosts = (uint8_t)(e.steps - e.hits);
      }
    }
  // Quantiser: the notes allowed, from the scale, the root and the user scales
  for (int n = 0; n < kNumOutputs; ++n) eff[n].qmask = QuantMask(eff[n].scale, eff[n].root, s.setup.user_scale);
}

void SanitiseGlobalRoute(Route &r) {
  if (r.source == ModSource::kOff) {
    r = Route();
    return;
  }
  if (!ModSourceOffered(r.source) || r.kind != TargetKind::kParam || !GlobalTargetOffered(r.target)) {
    r = Route();
    return;
  }
  if (r.amount < -100) r.amount = -100;
  if (r.amount > 100) r.amount = 100;
  if (r.offset < -100) r.offset = -100;
  if (r.offset > 100) r.offset = 100;
  if ((int)r.hold > (int)HoldMode::kBar) r.hold = HoldMode::kTrack;
  if (r.slew_ms > kMaxSlewMs) r.slew_ms = kMaxSlewMs;
}

int FindRoute(const OutputConfig &o, TargetKind kind, uint8_t target) {
  for (int i = 0; i < kMaxRoutesPerOutput; ++i) {
    const Route &r = o.mod[i];
    if (r.source != ModSource::kOff && r.kind == kind && r.target == target) return i;
  }
  return -1;
}

int FreeRoute(const OutputConfig &o) {
  for (int i = 0; i < kMaxRoutesPerOutput; ++i)
    if (o.mod[i].source == ModSource::kOff) return i;
  return -1;
}

int RoutesInUse(const OutputConfig &o) {
  int n = 0;
  for (const Route &r : o.mod) n += r.source != ModSource::kOff;
  return n;
}

bool SameRoutes(const OutputConfig &a, const OutputConfig &b) {
  int i = 0, j = 0;
  for (;;) {
    while (i < kMaxRoutesPerOutput && a.mod[i].source == ModSource::kOff) ++i;
    while (j < kMaxRoutesPerOutput && b.mod[j].source == ModSource::kOff) ++j;
    if (i == kMaxRoutesPerOutput || j == kMaxRoutesPerOutput) return i == j;
    const Route &x = a.mod[i++], &y = b.mod[j++];
    if (x.source != y.source || x.kind != y.kind || x.target != y.target || x.amount != y.amount ||
        x.offset != y.offset || x.hold != y.hold || x.slew_ms != y.slew_ms)
      return false;
  }
}

void SanitiseRoutes(OutputConfig &o) {
  for (int i = 0; i < kMaxRoutesPerOutput; ++i) {
    Route &r = o.mod[i];
    bool keep = ValidRoute(r);
    for (int j = 0; j < i && keep; ++j)
      keep = !(o.mod[j].source != ModSource::kOff && o.mod[j].kind == r.kind && o.mod[j].target == r.target);
    if (!keep) {
      r = Route();
      continue;
    }
    if (r.amount < -100) r.amount = -100;
    if (r.amount > 100) r.amount = 100;
    if (r.offset < -100) r.offset = -100;
    if (r.offset > 100) r.offset = 100;
    if ((int)r.hold > (int)HoldMode::kBar) r.hold = HoldMode::kTrack;
    if (r.slew_ms > kMaxSlewMs) r.slew_ms = kMaxSlewMs;
    if (r.kind == TargetKind::kTrigger) {
      r.amount = 100;
      r.offset = 0;
      r.hold = HoldMode::kTrack;
      r.slew_ms = 0;
    }
  }
}

void TriggerTable(const OutputConfig out[kNumOutputs], uint8_t table[kNumTrigActSources][kNumOutputs]) {
  for (int s = 0; s < kNumTrigActSources; ++s)
    for (int n = 0; n < kNumOutputs; ++n) table[s][n] = 0;
  for (int n = 0; n < kNumOutputs; ++n)
    for (const Route &r : out[n].mod) {
      if (!ValidRoute(r) || r.kind != TargetKind::kTrigger) continue;
      const int src = r.source <= ModSource::kCv4 ? 4 + (int)r.source - (int)ModSource::kCv1
                                                  : (int)r.source - (int)ModSource::kTr1;
      table[src][n] |= (uint8_t)(1u << r.target);
    }
}

}  // namespace tt
