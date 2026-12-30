// isochron – the alarm clock for exact output edges
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Wakes the firmware shortly before the next output change, then waits for the
// exact processor cycle and calls the handler, which writes the outputs at once.
// This is what makes the edges independent of the 60 µs heartbeat (R1 rule 1).
#pragma once
#include <stdint.h>

namespace tt {

class EdgeTimer {
public:
  using Handler = void (*)();
  static void Init(Handler h);
  // Wake at this time (64-bit cycles); kNever (INT64_MAX) = no alarm.
  static void Arm(int64_t t);
  // Run the handler as soon as possible (after a command was posted).
  static void Kick();
  // Wait for the exact cycle (only from the handler, a few µs at most).
  static void SpinUntil(int64_t t);
  // Is no alarm due in the next 'cycles'? The display only sends when it is.
  static bool QuietFor(uint32_t cycles);
  // Measured processor cycles per alarm tick (for the SYS page).
  static float cycles_per_tick() { return cpt_; }
  // Lateness of the last alarm before the spin (cycles; negative = early, normal).
  static int32_t last_lateness() { return lateness_; }
  static void Isr();
  // Safety net: true if an armed alarm is more than 10 µs overdue (the heartbeat
  // then wakes the handler itself). Counts how often that happened.
  static bool Overdue();
  static uint32_t overdue_count() { return overdue_; }  // safety-net wake-ups (should stay 0)
  static uint32_t missed_count() { return missed_; }    // compares caught in Arm

  // Wake this many cycles before the edge and spin the rest.
  static constexpr uint32_t kLeadCycles = F_CPU / 500000;  // 2 µs (600 cycles at 300 MHz, 1200 at 600 MHz)

private:
  static Handler handler_;
  static float cpt_;
  static volatile bool armed_;
  static volatile uint32_t target32_;
  static volatile bool far_;  // target beyond the longest sleep
  static volatile int32_t lateness_;
  static volatile uint32_t overdue_;
  static uint32_t missed_;
};

}  // namespace tt
