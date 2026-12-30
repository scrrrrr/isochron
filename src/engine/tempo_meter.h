// isochron – tempo of an external clock for the display, with its tenths Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The clock itself follows the external pulses with a fast filter (Clock, PeriodFilter:
// four intervals), because the outputs must react at once (R1). The number on the main
// screen needs the opposite: a steady value. TempoMeter keeps the time stamps of the last
// pulses (up to 2 s) and lays a straight line through them (least squares): the slope is
// the time per pulse, and the scatter of the stamps around the line says how far the
// tenths can be trusted. A source with a jittery clock (MIDI through a DAW) gets whole
// BPM only.
//
// The edge interrupt writes (Add, Restart); the main loop reads (Estimate) four times a
// second. A tempo change shows at once: the older pulses are then left out. Reading copies the stamps without blocking the interrupt: a sequence counter
// tells whether a pulse came in while copying (then it copies again).
#pragma once
#include <stdint.h>
#include "config.h"

namespace tt {

using Cycles = int64_t;

class TempoMeter {
public:
  static constexpr int kLen = 128;  // stamps kept (24 PPQN at 340 BPM: 136 pulses a second)
  void Reset();
  // A pulse at t (cycles). Interrupt side.
  void Add(Cycles t);
  // A real tempo change: start again from the last two pulses. Interrupt side.
  void Restart();

  struct Result {
    bool valid = false;   // at least 5 pulses in the window
    int bpm10 = 0;        // tempo in tenths of a BPM
    bool tenths = false;  // the tenth is trustworthy (about 95 % within ±0.1 BPM)
    float spread = 0;     // estimated uncertainty in BPM (one sigma)
  };
  // now: the current time; cps: cycles per second; beats_per_pulse: as Clock (PPQN, ratio).
  // window_s: the length of the window (2 s, at least eight intervals). Main loop side.
  Result Estimate(Cycles now, double cps, double beats_per_pulse, double window_s = 2.0) const;

private:
  Cycles t_[kLen] = {};
  volatile uint32_t seq_ = 0;  // odd while the interrupt writes
  volatile int head_ = 0;      // next place to write
  volatile int n_ = 0;         // stamps in use
  mutable Cycles since_ = 0;   // stamps before this are from an older tempo (main loop side)
};

}  // namespace tt
