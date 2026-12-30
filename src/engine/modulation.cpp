// isochron – modulation
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/modulation.h"
#include <math.h>

namespace tt {

static_assert(static_cast<int>(OutputParam::kCount) <= 64, "out_active_ is a 64-bit mask");
static_assert(static_cast<int>(GlobalParam::kCount) <= 8, "global_active_ is an 8-bit mask");
static_assert(static_cast<int>(TriggerAction::kCount) <= 8, "events_ are 8-bit masks");

namespace {

// Voltage that gives a setting its whole range.
constexpr float kFullRangeVolts = 5.0f;

// How far a value must go past the middle of a step before it changes
// step. Without this gap, a voltage exactly on the boundary
// between two steps would keep jumping back and forth.
constexpr float kHysteresisSteps = 0.2f;

float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

int SourceIndex(ModSource s, ModSource first) {
  return static_cast<int>(s) - static_cast<int>(first);
}

bool IsCv(ModSource s) { return s >= ModSource::kCv1 && s <= ModSource::kCv4; }
bool IsTr(ModSource s) { return s >= ModSource::kTr1 && s <= ModSource::kTr4; }
bool IsOut(ModSource s) { return s >= ModSource::kOut1 && s <= ModSource::kOut4; }
bool IsInt(ModSource s) { return s >= ModSource::kInt1 && s <= ModSource::kInt4; }

// Schmitt trigger: on from kGateOnVolts, off only below kGateOffVolts.
bool SchmittGate(float volts, bool was_on) {
  return was_on ? volts > kGateOffVolts : volts >= kGateOnVolts;
}

// 5 V with Amount 100 % is the whole range; for tempo that range is one octave.
float VoltsPerUnit(const Route& r) {
  (void)r;
  return kFullRangeVolts;
}

// Contribution of a row: voltage × Amount + Offset, as a fraction of the range.
float Contribution(const Route& r, float volts, float volts_per_unit) {
  return volts / volts_per_unit * (r.amount / 100.0f) + r.offset / 100.0f;
}

}  // namespace

float StepWithHysteresis(float raw, int16_t& memory) {
  const float nearest = roundf(raw);
  if (memory == INT16_MIN) {
    memory = static_cast<int16_t>(nearest);
  } else if (fabsf(raw - memory) > 0.5f + kHysteresisSteps) {
    memory = static_cast<int16_t>(nearest);
  }
  return memory;
}

void ModMatrix::Reset() {
  for (int o = 0; o < kNumOutputs; ++o) {
    for (auto& st : out_state_[o]) st = RouteState();
    for (int p = 0; p < static_cast<int>(OutputParam::kCount); ++p) {
      out_delta_[o][p] = 0.0f;
      out_step_[o][p]  = kUnset;
    }
    out_active_[o]   = 0;
    step_pending_[o] = false;
    out_gate_[o]     = false;
    events_[o]       = 0;
    gates_[o]        = 0;
  }
  for (auto& st : global_state_) st = RouteState();
  for (int p = 0; p < static_cast<int>(GlobalParam::kCount); ++p) {
    global_delta_[p] = 0.0f;
    global_step_[p]  = kUnset;
  }
  global_active_ = 0;
  beat_pending_  = false;
  bar_pending_   = false;
  for (bool& g : cv_gate_) g = false;
  for (bool& g : int_gate_) g = false;
}

void ModMatrix::NotifyStep(int output) { step_pending_[output] = true; }
void ModMatrix::NotifyBeat() { beat_pending_ = true; }
void ModMatrix::NotifyBar() { bar_pending_ = true; }

float ModMatrix::SourceVolts(ModSource s, const ModInputs& in) const {
  if (IsCv(s)) return in.cv_volts[SourceIndex(s, ModSource::kCv1)];
  if (IsTr(s)) return in.tr_gate[SourceIndex(s, ModSource::kTr1)] ? kFullRangeVolts : 0.0f;
  if (IsOut(s)) return in.out_volts[SourceIndex(s, ModSource::kOut1)];
  if (IsInt(s)) return in.int_volts[SourceIndex(s, ModSource::kInt1)];
  return 0.0f;
}

bool ModMatrix::SourceGate(ModSource s, const ModInputs& in) const {
  if (IsCv(s)) return cv_gate_[SourceIndex(s, ModSource::kCv1)];
  if (IsTr(s)) return in.tr_gate[SourceIndex(s, ModSource::kTr1)];
  if (IsOut(s)) return out_gate_[SourceIndex(s, ModSource::kOut1)];
  if (IsInt(s)) return int_gate_[SourceIndex(s, ModSource::kInt1)];
  return false;
}

void ModMatrix::UpdateGates(const ModInputs& in) {
  for (int i = 0; i < kNumCvIn; ++i) cv_gate_[i] = SchmittGate(in.cv_volts[i], cv_gate_[i]);
  for (int i = 0; i < kNumOutputs; ++i) out_gate_[i] = SchmittGate(in.out_volts[i], out_gate_[i]);
  for (int i = 0; i < kNumIntMods; ++i) int_gate_[i] = SchmittGate(in.int_volts[i], int_gate_[i]);
}

// Voltage of a row after 'Hold' and 'Slew'.
float ModMatrix::RouteVolts(const Route& r, RouteState& st, const ModInputs& in, bool latch_now,
                            float dt_seconds) {
  const float now = SourceVolts(r.source, in);

  // Hold: only take on a new value if the row follows continuously or the
  // matching step or bar has just begun.
  if (!st.primed || r.hold == HoldMode::kTrack || latch_now) st.latched_volts = now;

  // Slew: glide to the new value in small steps.
  if (!st.primed || r.slew_ms == 0) {
    st.slewed_volts = st.latched_volts;
  } else {
    const float tau = (r.slew_ms > kMaxSlewMs ? kMaxSlewMs : r.slew_ms) / 1000.0f;
    st.slewed_volts += (st.latched_volts - st.slewed_volts) * (dt_seconds / (tau + dt_seconds));
  }
  st.primed = true;
  return st.slewed_volts;
}

void ModMatrix::Tick(const ModConfig& config, const ModInputs& in, float dt_seconds) {
  UpdateGates(in);

  // 1. Rows of the outputs
  for (int o = 0; o < kNumOutputs; ++o) {
    for (int p = 0; p < static_cast<int>(OutputParam::kCount); ++p) out_delta_[o][p] = 0.0f;
    out_active_[o] = 0;
    uint8_t gates  = 0;

    for (int i = 0; i < kMaxRoutesPerOutput; ++i) {
      const Route& r = config.output[o][i];
      RouteState& st = out_state_[o][i];
      if (r.source == ModSource::kOff) continue;

      if (r.kind == TargetKind::kTrigger) {
        // Trigger action: a rising edge reports an event; the gate itself
        // counts for actions such as Hold and Fill, which only act while it is high.
        if (r.target >= static_cast<uint8_t>(TriggerAction::kCount)) continue;
        const bool gate = SourceGate(r.source, in);
        const uint8_t bit = 1u << r.target;
        if (gate && !st.prev_gate) events_[o] |= bit;
        if (gate) gates |= bit;
        st.prev_gate = gate;
        continue;
      }

      if (r.target >= static_cast<uint8_t>(OutputParam::kCount)) continue;
      const bool latch = (r.hold == HoldMode::kStep && step_pending_[o]) ||
                         (r.hold == HoldMode::kBar && bar_pending_);
      const float volts = RouteVolts(r, st, in, latch, dt_seconds);
      const bool octaves = r.target == static_cast<uint8_t>(OutputParam::kDivision);
      out_delta_[o][r.target] += Contribution(r, volts, octaves ? 1.0f : kFullRangeVolts);
      out_active_[o] |= 1ull << r.target;
    }
    gates_[o]        = gates;
    step_pending_[o] = false;
  }

  // 2. Rows of the whole module
  for (int p = 0; p < static_cast<int>(GlobalParam::kCount); ++p) global_delta_[p] = 0.0f;
  global_active_ = 0;
  for (int i = 0; i < kMaxGlobalRoutes; ++i) {
    const Route& r = config.global[i];
    if (r.source == ModSource::kOff || r.kind != TargetKind::kParam) continue;
    if (r.target >= static_cast<uint8_t>(GlobalParam::kCount)) continue;
    const bool latch = (r.hold == HoldMode::kStep && beat_pending_) ||
                       (r.hold == HoldMode::kBar && bar_pending_);
    const float volts = RouteVolts(r, global_state_[i], in, latch, dt_seconds);
    global_delta_[r.target] += Contribution(r, volts, VoltsPerUnit(r));
    global_active_ |= 1u << r.target;
  }
  beat_pending_ = false;
  bar_pending_  = false;
}

float ModMatrix::Value(int output, OutputParam param, float base, int steps) {
  const int p             = static_cast<int>(param);
  const ParamRange& range = RangeOf(param);
  if (!(out_active_[output] & (1ull << p))) {
    out_step_[output][p] = kUnset;  // without modulation, the set value applies
    return base;
  }

  // Range of the setting. Hits and Rotate depend on the length of the pattern.
  float lo = range.min, hi = range.max;
  const bool wraps = (param == OutputParam::kRotate) && steps > 0;
  if (param == OutputParam::kHits && steps > 0) hi = static_cast<float>(steps);
  if (wraps) {
    lo = 0.0f;
    hi = static_cast<float>(steps);  // one full turn
  }

  float v = base + out_delta_[output][p] * (hi - lo);
  if (wraps) {
    // Rotate wraps: first round to whole steps, then fold into 0..steps−1.
    const float stepped = StepWithHysteresis(v, out_step_[output][p]);
    float w             = fmodf(stepped, static_cast<float>(steps));
    return w < 0.0f ? w + steps : w;
  }
  v = Clamp(v, lo, hi);
  return range.stepped ? StepWithHysteresis(v, out_step_[output][p]) : v;
}

float ModMatrix::GlobalValue(GlobalParam param, float base) {
  const int p             = static_cast<int>(param);
  const ParamRange& range = RangeOf(param);
  if (!(global_active_ & (1u << p))) {
    global_step_[p] = kUnset;
    return base;
  }
  float v = base + global_delta_[p] * (range.max - range.min);
  v       = Clamp(v, range.min, range.max);
  return range.stepped ? StepWithHysteresis(v, global_step_[p]) : v;
}

int ModMatrix::Bpm(int base_bpm) {
  const int p             = static_cast<int>(GlobalParam::kBpm);
  const ParamRange& range = RangeOf(GlobalParam::kBpm);
  if (!(global_active_ & (1u << p))) {
    global_step_[p] = kUnset;
    return base_bpm;
  }
  // Tempo × 2 to the power of (octaves). One octave more = twice as fast.
  float bpm = base_bpm * exp2f(global_delta_[p]);
  bpm       = Clamp(bpm, range.min, range.max);
  return static_cast<int>(StepWithHysteresis(bpm, global_step_[p]));
}

uint8_t ModMatrix::TakeTriggerEvents(int output) {
  const uint8_t e = events_[output];
  events_[output] = 0;
  return e;
}

float ModMatrix::Delta(int output, OutputParam param) const {
  return out_delta_[output][static_cast<int>(param)];
}

bool ModMatrix::IsModulated(int output, OutputParam param) const {
  return (out_active_[output] & (1ull << static_cast<int>(param))) != 0;
}

}  // namespace tt
