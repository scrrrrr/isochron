// isochron – clock check: how steady is the clock at the Clock input?
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Watches the pulses at the first input with the role Clock, whatever the clock
// source, and works out per beat: the tempo, how much the pulses jitter and how
// the tempo drifts. Shown on the second monitor page.
#pragma once
#include <stdint.h>

namespace tt {

class ClockWatch {
public:
  using Cycles = int64_t;
  static constexpr int kStamps = 256;   // pulses buffered between two updates
  static constexpr int kBeats = 60;     // beats kept
  static constexpr int kChartBeats = 55;  // beats in the strip chart and the drift (one pixel each)
  static constexpr int kAvgBeats = 16;  // beats in the tempo shown
  static constexpr int kJitterBeats = 4;
  static constexpr int kMaxPpqn = 24;
  static constexpr int kMaxSegs = 8;    // tempo steps remembered (a part each)
  static constexpr int kStepBeats = 3;  // beats that show a step in the tempo

  struct View {
    bool valid = false;        // pulses arrive: bpm is meaningful
    double bpm = 0;
    int decimals = 0;          // 2, 1 or 0, by how sure the tempo is
    bool jitter_ok = false;    // enough pulses for the jitter
    double jitter_pct = 0;     // std. dev. of the pulse intervals in % of the interval
    double jitter_ms = 0;      // the same in ms
    bool drift_ok = false;     // enough beats for the drift
    double drift_ms = 0;       // largest |dev[]|
    int n = 0;                 // beats in dev[], oldest first
    // Drift as time: how many ms each beat comes early (-) or late (+) against a straight
    // clock at the average tempo of these beats (a line through their times). A step in
    // the tempo starts a new part with a line of its own; drift_ms is the newest part's.
    float dev[kChartBeats] = {};
    int nseg = 0;                    // parts that start inside the chart
    int seg[kMaxSegs] = {};          // index in dev[] of the first beat of each, oldest first
  };

  // Trigger interrupt: a pulse at the watched input.
  void Add(Cycles t) {
    stamps_[count_ % kStamps] = t;
    count_ = count_ + 1;
  }
  // Start again (input changed).
  void Reset();
  // Main loop: takes the new pulses and returns the result. cps = processor cycles
  // per second, ppqn = pulses per beat at that input.
  const View &Update(Cycles now, double cps, int ppqn);
  const View &view() const { return view_; }

private:
  void Restart();
  void Interval(Cycles iv);
  void Accept(double iv);
  void Evaluate(Cycles now);

  volatile Cycles stamps_[kStamps] = {};
  volatile uint32_t count_ = 0;
  uint32_t done_ = 0;          // pulses taken over
  bool reset_ = true;          // Reset() asked for (done in the main loop)
  bool have_last_ = false;
  Cycles last_ = 0;            // newest pulse taken over
  double cps_ = 600e6;
  int ppqn_ = 24;

  // pulse intervals of the last kJitterBeats beats (for the jitter and the 5 % check)
  double iv_[kJitterBeats * kMaxPpqn] = {};
  int iv_n_ = 0, iv_head_ = 0;
  // the interval left out last (a single stray one), 0 = none
  double stray_ = 0;
  // the beat being collected
  double beat_sum_ = 0;
  int beat_pulses_ = 0;
  // beat lengths in cycles, oldest first in ring order
  double beat_[kBeats] = {};
  double beat_end_[kBeats] = {};  // seconds since the start, for the drift line
  int beat_n_ = 0, beat_head_ = 0;
  double t_run_ = 0;              // seconds since the start of this run
  // Tempo steps: beat numbers (counted from the start of the run) where a part begins.
  uint32_t beats_ = 0;            // beats of this run
  uint32_t seg_[kMaxSegs] = {};
  int seg_n_ = 0;                 // steps remembered, oldest first
  void CheckStep();

  uint32_t PartStart() const { return seg_n_ ? seg_[seg_n_ - 1] : 0; }

  View view_;
};

}  // namespace tt
