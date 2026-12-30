// isochron – trigger inputs TR1 to TR4
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Pin handling after O_C / Phazerville OC_digital_inputs (Patrick Dowling, djphazer).
// Modified for isochron: GPIO interrupts store ARM cycle-counter timestamps so the
// clock engine can measure external clocks with sub-microsecond resolution
// instead of the 60 us ISR grid.
//
// Detects triggers and gates at TR1 to TR4. Every rising edge is
// stored with an exact timestamp so that isochron can measure the tempo
// of an external clock very accurately.
#pragma once
#include <stdint.h>

namespace tt {

class TrigIn {
public:
  // Set up the inputs.
  static void Init();
  static void Scan();

  // New triggers since the previous pass, bit 0 = TR1.
  static uint32_t edges() { return edges_; }
  static bool edge(int n) { return edges_ & (1u << n); }
  // Is a gate present at this input right now?
  static bool gate(int n);
  // Times of the last two triggers, for measuring tempo.
  static uint32_t last_edge_cycles(int n) { return last_ts_[n]; }
  static uint32_t prev_edge_cycles(int n) { return prev_ts_[n]; }
  // Number of all triggers since power-on.
  static uint32_t count(int n) { return count_[n]; }

  // Shortest time between two triggers since the last ResetMin(), in CPU cycles
  // (0 = fewer than two triggers). For the hardware test.
  static uint32_t min_interval_cycles(int n) { return min_dt_[n]; }
  static void ResetMin() { for (int n = 0; n < 4; ++n) min_dt_[n] = 0; }

  static void OnEdge(int n);
  // Firmware: called on every rising edge, straight from the interrupt, with the
  // input (0–3) and its exact 32-bit cycle timestamp.
  using EdgeFn = void (*)(int n, uint32_t stamp);
  static void SetEdgeCallback(EdgeFn f) { on_edge_ = f; }

private:
  static volatile uint32_t count_[4];
  static volatile uint32_t last_ts_[4];
  static volatile uint32_t prev_ts_[4];
  static volatile uint32_t min_dt_[4];
  static uint32_t seen_[4];
  static volatile uint32_t edges_;
  static EdgeFn on_edge_;
};

}
