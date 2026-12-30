// isochron – the master clock
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Keeps the musical position (in beats = crotchets) and turns positions into
// exact times in processor cycles, and back. Every output asks the clock "when
// is position p?" and gets one exact cycle count, so nothing is ever added up
// step by step and nothing can drift (requirement R1).
//
// Internal clock: position p is reached at   anchor + W(p) × period,
// where period = cycles per beat and W is the swing warp (identity at 50 %).
// A tempo change moves the anchor so the position carries on without a jump.
//
// External clock (TR1): position advances by a fixed amount per clock pulse.
// Between two pulses, positions are timed from the last pulse with the measured
// period. A position on or after the next pulse is not given a time at all: it
// waits for that pulse, so an output never fires early if the clock is late,
// and fires at once (never lost) if the clock is early.
#pragma once
#include <stdint.h>
#include "config.h"
#include "engine/tempo_meter.h"

namespace tt {

using Cycles = int64_t;
static constexpr Cycles kNever = INT64_MAX;

enum class Transport : uint8_t { kStopped, kPlaying, kPaused };
enum class ClockSource : uint8_t { kInt, kExt };
enum class ResetTiming : uint8_t { kNow, kNextBeat, kNextBar };

// External clock ratio (System › Clock › Ext Ratio): ÷4 … ×4.
static constexpr int kNumExtRatios = 7;
static constexpr int kDefaultExtRatio = 3;  // ×1
struct ExtRatio { uint8_t mul, div; const char *label; };
static constexpr ExtRatio kExtRatios[kNumExtRatios] = {
    {1, 4, "÷4"}, {1, 3, "÷3"}, {1, 2, "÷2"}, {1, 1, "×1"}, {2, 1, "×2"}, {3, 1, "×3"}, {4, 1, "×4"}};
static constexpr uint8_t kExtPpqnValues[] = {1, 2, 4, 8, 24};
static constexpr int kNumPpqnValues = 5;

static constexpr int kMinBpm = 10, kMaxBpm = 340, kDefaultBpm = 120;
static constexpr int kMinSwing = 50, kMaxSwing = 75;
// Triplet swing: exactly 2/3, a step of its own between 66 and 67 % (a stored value apart
// from the whole percents). Shown and written as "66.7".
static constexpr uint8_t kSwingTriplet = 200;
inline double SwingFraction(int sw) { return sw == kSwingTriplet ? 2.0 / 3.0 : sw / 100.0; }
// The swing as a number for modulation and lists: 66.667 for the triplet.
inline float SwingValue(int sw) { return sw == kSwingTriplet ? 200.0f / 3.0f : (float)sw; }
inline bool SwingStored(int v, int lo) { return v == kSwingTriplet || (v >= lo && v <= kMaxSwing); }
// Place of a swing in the order lo … 66, 66.7, 67 … 75 (0 … SwingTop(lo)), and back.
inline int SwingRank(int sw, int lo) { return sw == kSwingTriplet ? 67 - lo : sw <= 66 ? sw - lo : sw - lo + 1; }
inline int SwingTop(int lo) { return kMaxSwing - lo + 1; }
inline int SwingAt(int r, int lo) { return r == 67 - lo ? kSwingTriplet : r < 67 - lo ? lo + r : lo + r - 1; }
// The swing 'delta' steps on from 'sw' in that order.
inline int StepSwing(int sw, int delta, int lo) {
  int r = SwingRank(sw, lo) + delta;
  r = r < 0 ? 0 : r > SwingTop(lo) ? SwingTop(lo) : r;
  return SwingAt(r, lo);
}

// Swing Grid: the note value whose pairs swing. Pairs of 1/8 to 1/64 lie inside a beat;
// pairs of 1/4 start again at each bar (an odd last beat stays straight).
struct SwingGrid { const char *label; double pair_beats; };
static constexpr SwingGrid kSwingGrids[] = {
    {"1/4", 2.0}, {"1/8", 1.0}, {"1/16", 0.5}, {"1/32", 0.25}, {"1/64", 0.125}};
static constexpr int kNumSwingGrids = sizeof(kSwingGrids) / sizeof(kSwingGrids[0]);
static constexpr uint8_t kDefaultSwingGrid = 2;  // 1/16, as before

struct ClockSettings {
  uint16_t bpm = kDefaultBpm;
  ClockSource source = ClockSource::kInt;
  uint8_t ppqn_index = 4;  // 24 PPQN
  uint8_t ratio_index = kDefaultExtRatio;
  ExtStart ext_start = kDefaultExtStart;
  uint8_t beats_per_bar = kDefaultBeatsPerBar;
  uint8_t swing = 50;      // %
  uint8_t swing_grid = kDefaultSwingGrid;  // index into kSwingGrids: which note values swing
  ResetTiming reset = ResetTiming::kNow;
};

// Filters the measured external clock period: average of the last four pulse
// intervals; a single interval more than 20 % off is ignored as a glitch, two
// in a row in the same direction count as a real tempo change.
class PeriodFilter {
public:
  void Reset() { n_ = 0; outliers_ = 0; }
  // Returns true if the interval was accepted into the average.
  bool Add(Cycles interval);
  bool valid() const { return n_ > 0; }
  int count() const { return n_; }
  double average() const;

private:
  static constexpr int kLen = 4;
  Cycles hist_[kLen] = {};
  int n_ = 0, head_ = 0;
  int outliers_ = 0, outlier_sign_ = 0;
};

class Clock {
public:
  void Init(double cycles_per_second);
  void Configure(const ClockSettings &s, Cycles now);
  const ClockSettings &settings() const { return s_; }

  // Transport. Start from Stopped begins at bar 1; from Paused it continues.
  void Start(Cycles now);
  void Pause(Cycles now);
  void Stop(Cycles now);
  Transport transport() const { return transport_; }
  // With an external clock and Manual start (or after Start was pressed while
  // stopped), playback begins at the next clock pulse.
  bool waiting_for_pulse() const { return wait_pulse_; }
  // External clock, playing: the position the next pulse will have (where the
  // outputs that wait for it fire), and the position of the last pulse.
  bool external() const { return s_.source == ClockSource::kExt; }
  bool ext_playing() const { return s_.source == ClockSource::kExt && transport_ == Transport::kPlaying; }
  // Positions of the pulses in straight (unswung) beats: compare with Warp(p) (A2).
  double next_pulse_pos() const { return wait_pulse_ ? pulse_pos_ : pulse_pos_ + BeatsPerPulse(); }
  double pulse_pos() const { return pulse_pos_; }

  // A reset (Reset input) at the time set under System › Clock › Reset.
  void RequestReset(Cycles now);
  // The time of a pending reset, or kNever. The engine calls Execute at that time.
  Cycles pending_reset_time() const { return reset_at_; }
  void ExecutePendingReset();

  // External clock pulse at TR1, with its exact timestamp. Returns true if the
  // position advanced (playing), so the outputs must be looked at again.
  bool ExtPulse(Cycles t);
  // Takes the interval of the last pulse into the tempo average. ExtPulse only
  // notes it, so the outputs on the pulse reach the DAC first (R1); the engine
  // calls this before it plans ahead.
  void TakeInterval();
  // Time at which the external clock counts as lost (Auto start), or kNever.
  Cycles ext_timeout_time() const;
  void ExtTimeout(Cycles now);  // called by the engine at that time

  // Musical position (beats) at time t, and the time of position p. TimeOf returns
  // kNever for a position that must wait for a clock pulse. 'swing' (here and below):
  // an output's own swing, 50 = straight … 75 %, or kSwingGlobal for the swing under
  // System › Clock. Every swing shares the clock's straight time, so they all agree at
  // each pair start.
  static constexpr int kSwingGlobal = -1;
  double PosAt(Cycles t, int swing = kSwingGlobal) const;
  Cycles TimeOf(double p, int swing = kSwingGlobal) const;
  // Cycles per beat (measured with an external clock), and the tempo shown.
  double period() const { return period_; }
  int display_bpm() const;
  // External clock: the steady tempo for the display, with its tenths when the source is
  // even enough. Main loop side.
  TempoMeter::Result DisplayTempo(Cycles now) const;
  bool ext_has_tempo() const { return filter_.valid(); }
  // Counts every start and every reset; outputs restart their steps when it changes.
  uint32_t epoch() const { return epoch_; }
  double cycles_per_second() const { return cps_; }

  // When position p is due if the clock goes on as measured – also beyond the next
  // pulse of an external clock, where TimeOf waits (kNever). Only for keeping the gap
  // before a step that waits for a pulse. The swing pair around position p: its start
  // offset and length in beats; false where nothing swings (the odd last beat of a
  // bar with Swing Grid 1/4).
  bool SwingPair(double p, double &base, double &len) const;
  Cycles ExpectedTimeOf(double p, int swing = kSwingGlobal) const;
  // Swing warp of a straight beat position (exposed for tests).
  double Warp(double p, int swing = kSwingGlobal) const;
  double Unwarp(double w, int swing = kSwingGlobal) const;

private:
  double BeatsPerPulse() const;
  void Rebase(Cycles t, double pos);

  ClockSettings s_;
  double cps_ = 300e6;
  Transport transport_ = Transport::kStopped;
  double period_ = 0;        // cycles per beat
  Cycles anchor_ = 0;        // time of warped position 0 (internal clock)
  double paused_pos_ = 0;
  uint32_t epoch_ = 0;
  Cycles reset_at_ = kNever;
  double reset_pos_ = 0;
  // External clock.
  PeriodFilter filter_;
  TempoMeter meter_;         // the steady tempo for the display
  Cycles pending_iv_ = 0;    // interval noted by ExtPulse, not yet averaged
  bool iv_pending_ = false;
  Cycles timeout_iv_ = 0;    // 2.5 average intervals, for the Auto stop
  Cycles last_pulse_ = 0;    // time of the last pulse
  bool have_pulse_ = false;
  double pulse_pos_ = 0;     // position at the last pulse
  bool wait_pulse_ = false;  // playback begins at the next pulse
  int stopped_pulses_ = 0;   // pulses seen while stopped (Auto start)
  bool reset_at_pulse_ = false;
};

}  // namespace tt
