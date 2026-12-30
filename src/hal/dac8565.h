// isochron – the four outputs
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Derived from O_C OC_DAC (C) 2013 Andrew Kroll, (C) 2015-2016 Patrick Dowling,
// Max Stadler, and Phazerville's Teensy 4 LPSPI4 FIFO writes (Paul Stoffregen).
// Modified for isochron.
//
// Writes the voltages for outputs A to D to the DAC chip.
// An output is set with a 16-bit value; which value gives which
// voltage is stored in the calibration.
#pragma once
#include <stdint.h>

namespace tt {

class Dac8565 {
public:
  // Set up; all outputs start at 0 V.
  static void Init(bool flip);

  // Queue a new value for output 0 to 3. It is written at the next
  // heartbeat.
  static inline void Set(int out, uint16_t code) { codes_[out] = code; }
  static inline uint16_t Get(int out) { return codes_[out]; }

  // Writes all four queued values (called by the heartbeat).
  static void Update();
  // Firmware: writes all four values immediately (from the edge interrupt). A
  // display piece that is still on the line is finished first (a few µs).
  static void WriteNow();
  // Hardware test only: false = update each channel separately (old O_C way).
  static void set_simultaneous(bool on) { simultaneous_ = on; }
  static bool simultaneous() { return simultaneous_; }

  // How often writing was skipped because the display was using the
  // line. Should stay at 0.
  static uint32_t skipped() { return skipped_; }

private:
  static volatile uint16_t codes_[4];
  static uint8_t map_[4];
  static volatile uint32_t skipped_;
  static volatile bool simultaneous_;
};

}
