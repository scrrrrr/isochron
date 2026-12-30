// isochron – modulation of the outputs Copyright (C) 2026 alh (alh@rawmedium.org) –
// GPLv3, see LICENSE
//
// Each output has up to eight connections (OutputConfig::mod). A connection either
// changes one setting of its output or fires a trigger action. The main loop calls
// ModRunner::Tick about once a millisecond: it reads CV 1–4 and TR 1–4 and works out
// the settings after modulation, which then go to the engine. Trigger actions do not
// pass through here: the trigger and CV interrupts post them at once (runtime.cpp),
// using the table from TriggerTable().
//
// One setting has at most one connection.
#pragma once
#include <stdint.h>
#include "config.h"
#include "engine/engine.h"
#include "engine/modulation.h"
#include "engine/settings.h"

namespace tt {

// Hold = Bar and the global Hold = Step take their value a little before the bar line
// (beat), so the new value already plays on the first step of the bar. The value has to
// reach the engine before that step: the clock position is up to 5 ms old, a pass runs
// every millisecond and the outputs' new rhythms go one per pass.
static constexpr double kHoldAheadSeconds = 0.015;
// Number of the bar (beat) that Hold counts, from the clock position in beats and the
// tempo; -1 for a negative position.
inline int32_t HoldCount(double pos, int beats_per_unit, int bpm) {
  if (pos < 0 || beats_per_unit <= 0) return -1;
  const double ahead = kHoldAheadSeconds * (bpm > 0 ? bpm : 0) / 60.0;
  return (int32_t)((pos + ahead) / beats_per_unit);
}

// Inputs of one pass.
struct ModFrame {
  float cv_volts[kNumCvIn] = {};
  bool tr_gate[kNumTrigIn] = {};
  float out_volts[kNumOutputs] = {};  // Out A–D: what the outputs put out now
  float int_volts[kNumIntMods] = {};  // Int 1–4 at the clock position
  uint32_t steps[kNumOutputs] = {};  // steps begun by each output (Engine::step_count)
  int32_t bar = -1;                  // number of the bar while the clock runs, else -1
  int32_t beat = -1;                 // number of the beat while the clock runs, else -1
};

// System › Modulation after a pass. Each value is the one set where no
// connection reaches it.
struct GlobalEff {
  uint8_t active = 0;      // bit n: a connection reaches GlobalParam n
  int bpm = 0;             // BPM connections only (5 V at Amount 100 % = one octave)
  int factor = kTempoFactorX1;  // Multiplier: index into kTempoFactors
  int swing = 0;
  int density = 0;         // −100 … +100 % on Probability and Hits of every output
  int rotate_first = 0, rotate_last = 0;
  // Tempo that the clock runs at: BPM times Multiplier, 10–340.
  int Tempo() const;
};

class ModRunner {
public:
  ModRunner() { Reset(); }
  void Reset();
  // base: the settings as set; eff: the same after modulation (the connections are
  // copied along). dt_seconds: time since the last call (Slew).
  void Tick(const OutputConfig base[kNumOutputs], const ModFrame &f, float dt_seconds,
            OutputConfig eff[kNumOutputs]);
  // The same with the connections of the whole module (System › Modulation): 'settings'
  // gives their routes and the values as set; 'g' gets the values after modulation, and
  // Density is applied to 'eff'.
  void Tick(const Settings &settings, const ModFrame &f, float dt_seconds, OutputConfig eff[kNumOutputs],
            GlobalEff &g);

private:
  // Continuous settings (%, Phase) change only once the value is clearly past the next
  // whole step, so a noisy CV does not send a new value to the engine every pass (R1).
  uint8_t Steady(int n, OutputParam p, float v, int hi);
  ModMatrix m_;
  int16_t steady_[kNumOutputs][(int)OutputParam::kCount];
  int16_t gsteady_[(int)GlobalParam::kCount];
  int32_t last_beat_;
  const Route *global_ = nullptr;
  uint32_t last_steps_[kNumOutputs];
  int32_t last_bar_;
  bool primed_;
};

// ---- connections of one output
// Index of the connection to a setting or trigger action, or -1.
int FindRoute(const OutputConfig &o, TargetKind kind, uint8_t target);
// A free place for a new connection, or -1 when all eight are in use.
int FreeRoute(const OutputConfig &o);
int RoutesInUse(const OutputConfig &o);
// The same connections in the same order (free places in between do not count).
bool SameRoutes(const OutputConfig &a, const OutputConfig &b);
// Connections offered in this version only, each target once (after loading).
void SanitiseRoutes(OutputConfig &o);
// A connection of System › Modulation: offered source and target, values in range.
void SanitiseGlobalRoute(Route &r);
// Trigger sources: 0–3 TR 1–4, 4–7 CV 1–4 (as OutputConfig::trig_source).
static constexpr int kNumTrigActSources = 8;
// For every trigger source and output the trigger actions it fires (bit n =
// TriggerAction n).
void TriggerTable(const OutputConfig out[kNumOutputs], uint8_t table[kNumTrigActSources][kNumOutputs]);
// Hold, Fill and Ratchet act while the gate is high; the others on each rising edge.
inline bool GateAction(TriggerAction a) {
  return a == TriggerAction::kHold || a == TriggerAction::kFill || a == TriggerAction::kRatchet;
}
static constexpr uint8_t kGateActionBits =
    (1u << (int)TriggerAction::kHold) | (1u << (int)TriggerAction::kFill) | (1u << (int)TriggerAction::kRatchet);

}  // namespace tt
