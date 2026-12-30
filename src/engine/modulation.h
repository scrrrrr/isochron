// isochron – modulation
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Modulation connects sources (CV inputs, trigger inputs, outputs)
// to targets (settings or trigger actions). Each connection is a
// row in a routing list: each output has its own list, plus
// one list for the whole module.
//
// This is how a value is calculated:
//   new value = set value + (voltage / 5 V × Amount + Offset) × range
// So 5 V with Amount 100 % moves a setting across its whole
// range. 0 V changes nothing, negative voltages lower the value.
// Division goes by 1 V per octave instead: +1 V twice as fast, Offset ±100 % = ±1 octave.
// Tempo (BPM): the range is one octave up and down: 5 V with Amount 100 % twice as fast,
// Offset ±100 % = ±1 octave.
// If several rows target the same setting, they are added together.
#pragma once
#include <stdint.h>
#include "config.h"
#include "engine/int_mod.h"
#include "engine/mod_params.h"

namespace tt {

// Where a row gets its signal from.
enum class ModSource : uint8_t {
  kOff,
  kCv1, kCv2, kCv3, kCv4,
  kTr1, kTr2, kTr3, kTr4,
  kOut1, kOut2, kOut3, kOut4,
  kInt1, kInt2, kInt3, kInt4,  // internal modulators, see int_mod.h
};

// When a row takes on a new value.
enum class HoldMode : uint8_t {
  kTrack,  // continuously, the value follows the voltage
  kStep,   // only at the output's next step (global rows: at the next beat)
  kBar,    // only at the start of the next bar
};

// Whether a row changes a setting or fires a trigger action.
enum class TargetKind : uint8_t { kParam, kTrigger };

// One row of the routing list.
struct Route {
  ModSource source  = ModSource::kOff;
  TargetKind kind   = TargetKind::kParam;
  uint8_t target    = 0;    // OutputParam, GlobalParam or TriggerAction
  int8_t amount     = 100;  // −100 to +100 %, negative reverses the effect
  int8_t offset     = 0;    // −100 to +100 % of the range, always added
  HoldMode hold     = HoldMode::kTrack;
  uint16_t slew_ms  = 0;    // 0 to 2000 ms: how long the value glides to its new target
};

static constexpr int kMaxRoutesPerOutput = 8;
// Sources offered: Off, CV 1–4, TR 1–4, Out A–D and Int 1–4 . Trigger actions are fired
// by the interrupts and take TR 1–4 and CV 1–4 only.
static constexpr int kNumModSourcesOffered = 17;
static constexpr int kNumTrigSourcesOffered = 9;
inline bool ModSourceOffered(ModSource s) { return s <= ModSource::kInt4; }
static constexpr int kMaxGlobalRoutes    = 8;
static constexpr uint16_t kMaxSlewMs     = 2000;

// Thresholds at which a voltage counts as a trigger or gate.
// The gate turns on at 1.5 V and only turns off again below 1.0 V. The gap
// stops a slow or noisy signal from triggering several times.
static constexpr float kGateOnVolts  = 1.5f;
static constexpr float kGateOffVolts = 1.0f;

// All routing lists. They are saved with the bank.
struct ModConfig {
  Route output[kNumOutputs][kMaxRoutesPerOutput];
  Route global[kMaxGlobalRoutes];
};

// Snapshot of all sources.
struct ModInputs {
  float cv_volts[kNumCvIn]       = {};
  bool tr_gate[kNumTrigIn]       = {};
  float out_volts[kNumOutputs]   = {};  // outputs from the previous pass
  float int_volts[kNumIntMods]   = {};  // internal modulators, see IntModVolts()
};

class ModMatrix {
 public:
  ModMatrix() { Reset(); }

  // Back to the start, e.g. after loading a bank.
  void Reset();

  // Reads the sources and recalculates all offsets.
  // dt_seconds is the time since the last call.
  void Tick(const ModConfig& config, const ModInputs& inputs, float dt_seconds);

  // The clock reports steps, beats and bar starts. After that, rows
  // set to 'Step' or 'Bar' take on a new value at the next tick.
  void NotifyStep(int output);
  void NotifyBeat();
  void NotifyBar();

  // Value of a setting after modulation. base is the set value.
  // The result is always within the allowed range; stepped settings are whole numbers.
  // steps = current Steps of the Euclidean pattern. Hits and Rotate take their
  // range from it: 100 % = as many steps as the pattern is long.
  // Rotate wraps around (past the end it continues at the start).
  float Value(int output, OutputParam param, float base, int steps = 0);
  float GlobalValue(GlobalParam param, float base);

  // Tempo after modulation, in octaves: with Amount 100 % +5 V doubles the tempo and
  // −5 V halves it. Offset ±100 % = ±1 octave.
  int Bpm(int base_bpm);

  // Trigger actions of an output as bits (bit n = TriggerAction n).
  // TakeTriggerEvents: new triggers since the last call, cleared afterwards.
  // TriggerGates: actions whose gate is currently high (for Hold and Fill).
  uint8_t TakeTriggerEvents(int output);
  uint8_t TriggerGates(int output) const { return gates_[output]; }

  // Whether a CV input currently counts as an 'on' gate.
  bool CvGate(int cv) const { return cv_gate_[cv]; }

  // Sum of the rows of a setting, as a fraction of its range (Division: in octaves).
  float Delta(int output, OutputParam param) const;

  // Whether at least one row changes this setting (for the display).
  bool IsModulated(int output, OutputParam param) const;

 private:
  struct RouteState {
    float latched_volts = 0.0f;  // value after 'Hold'
    float slewed_volts  = 0.0f;  // value after 'Slew'
    bool primed         = false; // on the first pass the value applies at once
    bool prev_gate      = false;
  };

  float SourceVolts(ModSource s, const ModInputs& in) const;
  bool SourceGate(ModSource s, const ModInputs& in) const;
  float RouteVolts(const Route& r, RouteState& st, const ModInputs& in, bool latch_now,
                   float dt_seconds);
  void UpdateGates(const ModInputs& in);

  RouteState out_state_[kNumOutputs][kMaxRoutesPerOutput];
  RouteState global_state_[kMaxGlobalRoutes];

  float out_delta_[kNumOutputs][static_cast<int>(OutputParam::kCount)];
  uint64_t out_active_[kNumOutputs];
  float global_delta_[static_cast<int>(GlobalParam::kCount)];
  uint8_t global_active_;

  static constexpr int16_t kUnset = INT16_MIN;
  int16_t out_step_[kNumOutputs][static_cast<int>(OutputParam::kCount)];
  int16_t global_step_[static_cast<int>(GlobalParam::kCount)];

  bool step_pending_[kNumOutputs];
  bool beat_pending_;
  bool bar_pending_;

  bool cv_gate_[kNumCvIn];
  bool out_gate_[kNumOutputs];
  bool int_gate_[kNumIntMods];

  volatile uint8_t events_[kNumOutputs];
  uint8_t gates_[kNumOutputs];
};

float StepWithHysteresis(float raw, int16_t& memory);

}  // namespace tt
