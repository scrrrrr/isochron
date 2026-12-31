// isochron – the output engine
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Decides, for each of the four outputs, the exact time of its next change and
// the voltage after it. Times are processor cycles from the clock (clock.h):
// the firmware sleeps until the earliest one, wakes on the exact cycle and
// writes all four outputs at once (requirement R1).
//
// Output modes (Output › Mode):
//   Clock   – pulses at the division, shifted by Phase, high for Width % of a step
//   Euclid  – like Clock, but only the steps of a Euclidean pattern sound:
//             Steps, Hits spread as evenly as possible, Rests appended, Rotate moves
//             the base pattern within Steps + Rests, Ghosts extra random hits per pass
//   Bar Trigger – a pulse of Width ms at the start of every bar
//   Trigger – a pulse on every trigger at the chosen input, also while stopped
//   Start   – a pulse when the clock starts from stop (Width = 1–100 ms)
//   Stop    – a pulse when the clock stops (Width = 1–100 ms)
//   Gate    – high while the clock runs (and while paused), low when stopped
//   Off     – 0 V
// Voltage: low = Offset, high = Offset + Level, both in % of the Range.
// Probability (Clock, Euclid, Ext Trigger, Bar Trigger): each pulse sounds with this chance.
// Muted outputs stay low. Stop pressed twice sets every output to 0 V until the
// next start.
#pragma once
#include <math.h>
#include <stdint.h>
#include "engine/clock.h"
#include "engine/divisions.h"
#include "engine/modulation.h"
#include "engine/output_timing.h"

namespace tt {

// Output › Wave › Range. Values are stored in presets: a new range is appended.
enum class OutRange : uint8_t { k0to5, kPm3, kM3to6, k0to6 };
static constexpr int kNumRanges = 4;
struct RangeInfo { int16_t min_mv, max_mv; const char *label; };
static constexpr RangeInfo kRanges[kNumRanges] = {
    {0, 5000, "0–5 V"}, {-3000, 3000, "±3 V"}, {-3000, 6000, "−3 to +6 V"}, {0, 6000, "0–6 V"}};  // as in the manual
// The Range list in menu order (and for modulating Range): the two from 0 V first.
static constexpr OutRange kRangeList[kNumRanges] = {OutRange::k0to5, OutRange::k0to6, OutRange::kPm3, OutRange::kM3to6};
inline int RangeIndex(OutRange r) {
  for (int i = 0; i < kNumRanges; ++i) if (kRangeList[i] == r) return i;
  return 0;
}

// Mode Trigger: how long one triggered event lasts (Length), in beats.
static constexpr int kNumTrigLengths = 8;
struct TrigLength { uint8_t beats, per; const char *label; };
static constexpr TrigLength kTrigLengths[kNumTrigLengths] = {
    {1, 16, "1/16"}, {1, 8, "1/8"}, {1, 4, "1/4"}, {1, 2, "1/2"},
    {1, 1, "1"},     {2, 1, "2"},   {4, 1, "4"},   {8, 1, "8"}};

// Trigger sources: TR1–TR4 (exact, by interrupt) and CV1–CV4 (from 1.5 V).
static constexpr int kNumTrigSources = 8;

static constexpr uint32_t kMinPulseUs = 1000;  // shortest pulse, 1 ms
static constexpr uint32_t kMinGapUs = 500;     // shortest low time between two pulses
// Ratchet: every part of a step gets at least this long (1 ms pulse + 1 ms gap); with a
// shorter step fewer parts are played.
static constexpr uint32_t kMinRatchetPartUs = 2000;
// Forms are refreshed adaptively: about 256 times per step, on a shared grid of 125 us
// × 1, 2 or 4, so slow forms cost no more than before and all outputs due at once
// share one interrupt. R1: a refresh never runs within 50 us before a planned edge;
// the edge itself refreshes them instead.
static constexpr uint32_t kWaveTickUs = 500;      // slowest refresh (2 kHz)
static constexpr int kWaveTickDivs = 4;           // fastest = kWaveTickUs / 4 = 125 us
static constexpr int kWavePointsPerStep = 256;  // steps of at most a few mV on a slow form
static constexpr uint32_t kWaveGuardUs = 50;

struct OutputConfig {
  OutputMode mode = OutputMode::kClock;
  uint8_t division = kDefaultDivision;
  uint8_t phase = 0;        // % of a step
  uint8_t width = 50;       // % (Clock: of a step, Trigger: of Length)
  uint8_t pulse_ms = kDefaultStartStopWidth;  // Start, Stop: 1–100 ms
  uint8_t level = 100;      // % of the range
  uint8_t offset = 0;       // % of the range
  OutRange range = OutRange::k0to5;
  uint8_t trig_source = 0;  // 0–3 TR1–TR4, 4–7 CV1–CV4
  uint8_t trig_length = 2;  // 1/4 beat
  bool mute = false;
  // Euclid
  uint8_t steps = 8;        // 1–32: length of the base pattern
  uint8_t hits = 3;         // 0–Steps
  uint8_t rests = 0;        // 0 – (32 − Steps) empty steps after the base pattern
  uint8_t ghosts = 0;       // extra random hits per pass, on free steps of the base pattern
  uint8_t rotate = 0;       // 0 – Steps + Rests − 1
  uint32_t pattern = 0x11111111u;  // Mode Step: bit i = step i on; every fourth from the factory
  uint8_t probability = 100;  // %: chance that a pulse sounds
  // Wave
  WaveShape shape = WaveShape::kPulse;  // Triangle: Width = place of the peak (0 % falling ramp, 100 % rising)
  bool invert = false;      // mirrors the output between its low (Offset) and high value
  uint8_t smooth = 0;       // Smooth Random: form of the glide, 0 % straight (triangle) … 100 % cosine (sine)
  uint8_t ratchet = 1;      // parts per step, 1 = Off … kMaxRatchet
  uint8_t spacing = 100;    // Ratchet: share of the step the parts fill, 10–100 %
  uint8_t humanise = 0;     // Humanise 0 (Off) … 100 %: up to 50 ms, at most ¼ step
  // Humanise Cohesion 0–100 %: how much the outputs move together. 0 % one musician per
  // output (each wanders on its own), 100 % one musician for all (a shared movement on the
  // clock position, with a small part of its own left).
  uint8_t cohesion = 0;
  uint8_t reserved_c[3] = {};  // keeps the struct free of padding (stored byte by byte)
  // Quantiser: scale 0 = Off, 1–18 the scales of scales.h, 19–21 User 1–3; root 0–11 =
  // C–B. qmask: the notes allowed, bit 0 = C, worked out from both and the user scales
  // before the settings go to the engine (QuantMask); 0 = no quantising.
  uint8_t scale = 0;
  uint8_t root = 0;
  // Swing of this output: kOutSwingGlobal = follows System › Clock › Swing, 50 = Off
  // (straight), 51–75 % its own.
  uint8_t swing = 0;
  uint16_t qmask = 0;
  // Modulation: up to eight connections, each to one setting of this output or to a
  // trigger action. They move with the output (Rotate, copy). Not part of
  // operator== : the engine gets the settings after modulation.
  Route mod[kMaxRoutesPerOutput];

  bool operator==(const OutputConfig &o) const;
  bool operator!=(const OutputConfig &o) const { return !(*this == o); }
};
static_assert(sizeof(OutputConfig) == 32 + sizeof(Route) * kMaxRoutesPerOutput + 4,
              "OutputConfig has padding: add to reserved_c");

// Output › Groove › Swing.
static constexpr uint8_t kOutSwingGlobal = 0, kOutSwingOff = 50;
// The swing the clock is asked with for this output's steps.
inline int OutSwing(const OutputConfig &c) { return c.swing == kOutSwingGlobal ? -1 : c.swing; }
// Sanitised value: 0 = Global, else 50–75.
inline uint8_t SaneOutSwing(int v) {
  return v == kSwingTriplet ? kSwingTriplet : v < kOutSwingOff ? kOutSwingGlobal : v > 75 ? 75 : (uint8_t)v;
}

// Steps + Rests is never more than 32.
static constexpr int kMaxEuclidSteps = 32, kMaxEuclidLength = 32;
inline int MaxEuclidRests(int steps) { return kMaxEuclidLength - steps; }
// Euclid base pattern by the Björklund algorithm: bit b set = step b of the base
// pattern holds a hit (b = 0 … steps − 1). 8 steps, 5 hits = 10110110.
uint32_t EuclidMask(int steps, int hits);
// Output › Wave: the form at phase p (0 … 1), 0 = low … 1 = high (also for the preview).
// sh_prev: Smooth Random glides from it to sh; sh_pp (the value before sh_prev) and
// sh_next (the value after sh) shape the curve (-1: the same as sh_prev or sh).
double WaveValue(const OutputConfig &c, double p, uint16_t sh, uint16_t sh_prev = 0, int32_t sh_pp = -1,
                 int32_t sh_next = -1);
// Smooth Random between v1 and v2 (0 … 1) at phase p, with v0 before and v3 after:
// g = 0 straight, g = 1 Catmull-Rom (through every value without stopping), mixed between.
double SmoothRandom(double p, double g, double v0, double v1, double v2, double v3);
// Euclid: does step 'i' (0 … Steps + Rests − 1) of the pattern of 'c' hold a hit?
// Ghosts are not part of it (they change every pass).
bool EuclidHit(const OutputConfig &c, int i);
// Length of the pattern: Steps + Rests.
inline int EuclidLength(const OutputConfig &c) { return c.steps + c.rests; }
// Is step i a rest (an appended empty step)?
bool EuclidRest(const OutputConfig &c, int i);
// Index of step i in the base pattern (0 … Steps − 1), or -1 for a rest.
int EuclidBase(const OutputConfig &c, int i);

// Ratchet: the parts a step of 'step_us' microseconds is played as (1 = a normal step):
// the set count, fewer if a part would be shorter than kMinRatchetPartUs.
int RatchetFit(int ratchet, double step_us);
// Ratchet Spacing range in %: the parts fill this share of the step, from its start.
static constexpr int kMinSpacing = 10, kMaxSpacing = 100;
// Humanise: each step moves by up to kHumaniseMaxMs at 100 %, but never more than a
// quarter of the step. Internal clock only.
static constexpr float kHumaniseMaxMs = 50.0f;
inline float HumaniseLimitMs(int amount) { return kHumaniseMaxMs * amount / 100.0f; }
// Cohesion: the shared walk moves once per kCohesionGridBeats beats and is read in between
// in a straight line; kCohesionOwnMin is the share of an output's own walk at 100 % (as a
// share of the variance, so 0.01 leaves a tenth of the depth). The ring keeps the last
// kCohesionRing grid points: steps are planned only a little ahead of the clock.
static constexpr double kCohesionGridBeats = 1.0;
static constexpr float kCohesionOwnMin = 0.01f;
static constexpr int kCohesionRing = 64;
// The weights of the shared and the own walk for Cohesion c (0–100 %): the depth stays the
// same at every value (a² + b² = 1), and at 0 % the own walk is used unchanged.
inline void CohesionWeights(int c, float *shared, float *own) {
  const float x = (1.0f - kCohesionOwnMin) * (c < 0 ? 0 : c > 100 ? 100 : c) / 100.0f;
  *shared = sqrtf(x);
  *own = sqrtf(1.0f - x);
}
// The preview's walk (the engine has its own random source): step k's offset in steps,
// starting at 0 for step 0; each step moves it by up to a quarter of 'lim' either way.
inline double HumaniseOffset(long k, double lim) {
  double off = 0;
  for (long i = 1; i <= k && i < 4096; ++i) {
    const uint32_t h = (uint32_t)(i * 2654435761u) ^ 0x5bd1e995u;
    const double u = ((h >> 8) & 0xffff) / 32767.5 - 1.0;
    off += u * lim / 4;
    if (off > lim) off = lim;
    if (off < -lim) off = -lim;
  }
  return off;
}
// Has output c a connection to the trigger action Ratchet (then it ratchets only while
// that gate is high)?
bool RatchetGated(const OutputConfig &c);

// Factory setting of the four outputs: A ×1, B ×2, C ×4, D Bar Trigger.
void DefaultOutputs(OutputConfig out[kNumOutputs]);

class Engine {
public:
  void Init(double cycles_per_second);
  // Takes over new settings. Positions carry on; an output whose rhythm changed continues
  // with its next step after 'now'. deferred: the outputs are not planned here but
  // marked, and planned one at a time after the DAC write (PlanOne), so an edge that
  // falls due meanwhile goes out (a tempo or swing change by System › Modulation).
  void Configure(const ClockSettings &cs, const OutputConfig out[kNumOutputs], Cycles now,
                 bool step_at_now = false, bool deferred = false);

  // Transport (buttons, Start/Stop/Reset inputs).
  void Start(Cycles now);
  void Pause(Cycles now);
  void Stop(Cycles now);       // twice: all outputs to 0 V
  void Reset(Cycles now);
  Cycles last_now() const { return last_now_; }  // latest time Process ran to
  // Diagnosis: when output n's settings last changed (Configure, Modulate,
  // trigger action), and its next planned event. An edge planned before that change
  // (a step cut short by it) goes out at once by design: it is not late.
  Cycles changed_at(int n) const { return changed_t_[n]; }
  Cycles next_time(int n) const { return st_[n].next_t; }
  void ExtPulse(Cycles t);     // clock pulse at the Clock input
  void Trigger(int source, Cycles t);  // trigger at TR1–TR4 (0–3) or CV1–CV4 (4–7)

  // Modulation. New settings of one output after modulation: what only changes the
  // voltage applies at once; a new rhythm is planned after the DAC write (PlanOne),
  // nothing else is touched (R1).
  void Modulate(int n, const OutputConfig &o, Cycles now);
  // Trigger action at time t (Reset, Mute, Retrigger, Sample; Hold and Fill are gates).
  void ModAction(int n, TriggerAction a, Cycles t);
  // Hold and Fill: gates of output n (bit 0 Hold, bit 1 Fill).
  void ModGates(int n, uint8_t gates, Cycles t);
  static constexpr uint8_t kGateHold = 1, kGateFill = 2, kGateRatchet = 4;
  bool mod_muted(int n) const { return st_[n].mod_mute; }  // a Mute trigger has turned it round
  // Steps begun by output n, sounding or not (Hold Step of the modulation).
  uint32_t step_count(int n) const { return st_[n].steps_begun; }
  // The same, with the next step counted already when it begins within 'ahead_us' of
  // 'now' (Hold Step takes its value just before the step).
  // The step's place without its Phase counts: a Phase taken on that step could move it as
  // early as that.
  uint32_t step_count_ahead(int n, Cycles now, uint32_t ahead_us) const {
    return st_[n].steps_begun + (StepSoon(n, now, ahead_us) ? 1u : 0u);
  }
  // A new step begins within ahead_us (from its place without Phase).
  bool StepSoon(int n, Cycles now, uint32_t ahead_us) const {
    const State &s = st_[n];
    if (!s.up_step || s.up_t == kNever) return false;
    const Cycles grid = s.up_t - (Cycles)(StepCycles(n) * cfg_[n].phase / 100.0);
    return grid - now <= Us(ahead_us);
  }
  // Modulation taken for the coming step (Hold Step and Bar take it 15 ms early): the values
  // of the form wait for that step, the rhythm counts at once.
  static constexpr uint32_t kWaveAheadUs = 15000;
  // Ratchet: parts of the step playing now (1 = none).
  int ratchet_parts(int n) const { return st_[n].rat_n; }

  // The earliest time something has to happen, or kNever.
  Cycles NextEdgeTime() const;   // the same without the refresh of the forms
  Cycles NextEventTime() const;
  // Carries out everything due at or before 'now', in time order. defer = true:
  // outputs that fired are not planned ahead yet, so the caller can send the new
  // voltages to the DAC first and call PlanPending() afterwards (R1: the planning
  // costs microseconds on the Teensy). refresh = false: no refresh of the forms in
  // this call.
  void Process(Cycles now, bool defer = false, bool refresh = true);
  void PlanPending();

  // Output voltages in millivolts, and whether they changed since the last call.
  int16_t mv(int n) const { return mv_[n]; }
  bool TakeDirty() { const bool d = dirty_; dirty_ = false; return d; }
  bool high(int n) const { return st_[n].sig; }  // pulse state before mute
  bool zeroed() const { return zero_; }
  // Euclid: the step of the pattern played last (0 … Steps + Rests − 1), -1 when stopped
  // or not Euclid (for the walking mark in the preview).
  int euclid_step(int n) const { return PatternMode(cfg_[n].mode) ? st_[n].cur_step : -1; }

  const Clock &clock() const { return clock_; }
  Clock &clock() { return clock_; }
  const OutputConfig &output(int n) const { return cfg_[n]; }

  // Cycles of one step of output n at the current tempo (for the preview).
  double StepCycles(int n) const;
  double BarBeats() const { return cs_.beats_per_bar > 0 ? cs_.beats_per_bar : 4; }

private:
  struct State {
    int16_t q_note = INT16_MIN;
    bool sig = false;
    Cycles next_t = kNever;
    bool next_rise = false;
    int64_t next_k = 0;
    int64_t last_k = -1;
    bool inclusive = true;   // first step may be exactly at the current position
    uint32_t epoch = 0;
    Cycles fall_t = kNever;
    bool replan = false;     // to be planned ahead (after the DAC write)
    bool hold_pending = false;  // risen at rise_t; the fall is worked out when planning
    Cycles rise_t = 0;
    Cycles replan_t = 0;
    Cycles old_next_t = kNever;  // its next event before the replan: the most urgent is planned first
    bool at_pulse = false;   // its next step is exactly the next clock pulse
    Cycles fell_t = kNever;  // when its pulse last ended (a new step keeps the gap after it)
    double pulse_p = 0;
    int64_t pulse_k = 0;
    bool pulse_rise = true;  // the edge waiting for the pulse: rise (or fall)
    bool next_silent = false;   // the step at next_t does not sound (Euclid, Probability)
    bool pulse_silent = false;
    int64_t roll_k = -1;        // step whose outcome is known
    bool roll_base = true;      // … whether the pattern (and Ghosts, Fill) let it sound
    int16_t roll_u = -1;        // … its draw for Probability, 0–99 (−1: not drawn yet)
    int64_t ghost_pass = -1;    // pass of the pattern the ghosts were rolled for
    uint32_t ghost_mask = 0;    // bit b: base step b holds a ghost in this pass
    int cur_step = -1;          // Euclid: step played last
    uint16_t sh = 0;            // S&H, Smooth Random: the value of the current step (0–65535)
    uint16_t sh_prev = 0;       // Smooth Random: the value it glides from
    uint16_t sh_pp = 0;         // … the value before that
    uint16_t sh_next = 0;       // … the value of the next step, drawn one step ahead
    bool sh_ready = false;      // the four values are filled
    // Modulation (step 3a)
    int64_t k_off = 0;          // Reset action: step counted as step 1 of the pattern
    bool pat_reset = false;     // … taken at the next step that is planned
    bool mod_mute = false;      // Mute action: muted the other way round from the setting
    bool hold = false;          // Hold action: no new steps, the form stands still
    bool fill = false;          // Fill action: every step sounds
    bool retrig = false;        // Retrigger: a form started off the grid, until the next step
    double retrig_pos = 0;      // … clock position where it started
    uint32_t steps_begun = 0;
    // Ratchet: the step that runs now is played as rat_n parts, rat_j is the part that
    // runs. The count is decided when a step starts, never within it.
    uint8_t rat_n = 1;
    uint8_t rat_j = 0;
    uint8_t rat_sp = 100;
    // Humanise: a walk w in −1 … +1 (share of the limit), one step per output step
    float hum_w = 0;
    int64_t hum_k = -1;
    Cycles hum_next = 0;
    Cycles hum_cur = 0;
    uint32_t hum_rng = 0;
    uint8_t next_j = 0;         // part of the event at next_t (0 = a new step)
    Cycles up_t = kNever;       // the next rise, also while a pulse is still high (Hold Step)
    bool up_step = false;       // … and it begins a new step (not a Ratchet part)
    bool wave_pending = false;  // values of the form wait for the step that begins soon
    bool phase_moved = false;   // Phase changed: the next step is planned at its new time
    uint8_t pulse_j = 0;        // … of the event waiting for the next clock pulse
    bool rat_gate = false;      // Ratchet action: its gate is high
    Cycles rat_t0 = 0;          // External Trigger: start of the triggered event
  };
  // Index in the pattern of step k (after a Reset action).
  int64_t PatK(int n, int64_t k) const { return k - st_[n].k_off; }
  bool ConfigureOutput(int n, const OutputConfig &o, bool step_at_now, bool bar_changed, bool from_mod);
  bool Waving(int n) const;
  double WavePhase(int n, Cycles t) const;
  void TickWaves(Cycles now);
public:
  uint32_t wave_refreshes() const { return wave_refreshes_; }  // for the tests
  uint32_t fire_count() const { return fire_count_; }           // edges fired (diagnosis)
private:
  void NewRandom(int n);
  bool StepFires(int n, int64_t k);
  bool RollDecides(int n);  // the step rolled last, with the Probability of now
  static void CopyWave(OutputConfig &to, const OutputConfig &from);  // the values of the form
  OutputConfig wave_pend_[kNumOutputs];  // … that wait for the next step (State::wave_pending)
  int RatchetParts(int n, double step_cycles) const;
  void BeginParts(int n, double step_cycles);
  bool Humanising(int n) const;
  Cycles HumaniseOffset(int n, int64_t k, double pos);
  float CohesionShared(double pos);
  void HumaniseReset(int n);
  double PartsSpan(int n) const {
    return st_[n].rat_n > 1 ? st_[n].rat_sp / 100.0 : 1.0;
  }
  double TrigLen(int n) const;
  void RollGhosts(int n, int64_t pass);
  bool Chance(int pct);
  void Plan(int n, Cycles t);
  void PlanAll(Cycles t);
  void Fire(int n);
  void MarkReplan(int n, Cycles t) {
    State &s = st_[n];
    if (!s.replan) s.old_next_t = s.next_t;
    s.replan = true;
    s.replan_t = t;
    s.next_t = kNever;
  }
public:
  bool AnyReplan() const;
  // The output PlanOne would plan next (-1: none) and its key, the time of its next
  // event before the replan (kNever when it has just fired or had none).
  int ReplanCandidate(Cycles *key) const;
  // How long after a deferred change (Modulate, Configure deferred) it takes effect, so
  // the output is planned anew before its first new edge is due. 0 on the host.
  void SetReplanLead(Cycles c) { replan_lead_ = c; }
  // Plans the output that was due soonest before its replan. Returns whether others
  // still wait.
  bool PlanOne();
  // The next edge or other event of the outputs already planned (no replan times).
  Cycles NextFiringTime() const;
private:
  void Pulse(int n, Cycles t, Cycles hold);
  // phase >= 0: the form's phase is known (0 at the start of a step), so the clock
  // position is not worked out.
  void UpdateVoltage(int n, float phase = -1.0f);
  int Quantise(int n, int mv, int lo_mv, int hi_mv);
  Cycles ClockHold(int n) const;
  Cycles TriggerHold(int n) const;
  Cycles Us(uint32_t us) const { return (Cycles)(cps_ * us / 1e6); }

  Clock clock_;
  // Cohesion: the shared walk, one value per grid point since the start, the newest
  // kCohesionRing kept; begun anew with each start or reset (epoch).
  float coh_w_[kCohesionRing] = {};
  int64_t coh_hi_ = -1;
  uint32_t coh_rng_ = 0;
  uint32_t coh_epoch_ = 0xFFFFFFFFu;
  ClockSettings cs_;
  OutputConfig cfg_[kNumOutputs];
  State st_[kNumOutputs];
  int16_t mv_[kNumOutputs] = {0, 0, 0, 0};
  Cycles vt_ = 0;               // time the voltages are worked out for (forms)
  Cycles changed_t_[kNumOutputs] = {};  // last change of each output's settings (diagnosis)
  Cycles wave_next_ = 0;        // next refresh of any form
  Cycles wave_out_next_[kNumOutputs] = {};  // next refresh of each output
  Cycles wave_iv_[kNumOutputs] = {};        // … and its interval last time
  uint32_t wave_refreshes_ = 0;  // counted, for the tests
  uint32_t fire_count_ = 0;      // edges fired, for the diagnosis build
  Cycles WaveInterval(int n) const;  // refresh interval of output n (125 … 500 us)
  bool Refreshing(int n) const;      // a form that moves now (not S&H, not paused)
  Cycles wave_base_ = 37500;         // 125 us in cycles (kWaveTickUs / kWaveTickDivs), set in Init
  Cycles wave_guard_ = 15000;        // kWaveGuardUs in cycles, set in Init
  Cycles last_now_ = 0;              // latest time Process ran to: a refresh is never planned before it
  bool pos_cached_ = false;          // inside TickWaves: the clock position at vt_ …
  double pos_cache_ = 0;             // … worked out once for all outputs
  uint32_t rng_wave_ = 0x9E3779B9u;
  bool zero_ = false;
  bool dirty_ = true;
  double cps_ = 300e6;
  uint32_t rng_ = 0x9E3779B9u;
  Cycles replan_lead_ = 0;
};

}  // namespace tt
