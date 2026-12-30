// isochron – measuring the CV inputs
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Derived from Phazerville OC_ADC (Teensy 4 builtin ADC path: QTimer4 -> XBAR ->
// ADC_ETC -> ADC2 -> DMA), (C) Paul Stoffregen, Nicholas J. Michalek, based on
// O_C OC_ADC (C) Patrick Dowling, Max Stadler. Modified for isochron.
//
// Measures the voltages at CV1 to CV4. Measuring runs by itself in the
// background, about 66,000 times per second; the firmware regularly
// fetches the average and smooths it slightly.
#pragma once
#include <stdint.h>

namespace tt {

class Adc {
public:
  static constexpr int kResolution = 12;
  static constexpr int kSmoothBits = 8;
  static constexpr int kSmoothing = 4;

  // Starts measuring in the background.
  static void Init(bool flip);
  static void Scan();

  // Smoothed reading, about 410 counts per volt, 0 = 0 V.
  static int32_t value(int ch);
  // The same value without smoothing; responds faster.
  static int32_t value_fast(int ch);
  // Raw reading 0 to 4095, for calibration and testing.
  static uint32_t raw(int ch) { return raw_[ch] >> kSmoothBits; }
  // Voltage at the input in volts.
  static float volts(int ch);

  static uint32_t scans() { return scans_; }

private:
  static void Update(int ch, uint32_t value16);
  static volatile uint32_t raw_[4];
  static volatile uint32_t smoothed_[4];
  static volatile uint32_t scans_;
};

}
