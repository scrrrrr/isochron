// isochron – calibrating the scale of the CV inputs
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Output A (already calibrated, about 2 mV accurate) is patched into one CV
// input after the other. For each input the firmware sets eight known voltages
// from −2 V to +5 V, averages the reading at each one and fits a straight line
// through all eight points.
//
// Compared with the Phazerville routine (two single readings at 1 V and 3 V):
// - 7 V span instead of 2 V: reading noise affects the scale 3.5 times less;
// - each point is an average over 0.5 s instead of one reading;
// - the straight-line fit uses all points and reports how far the worst point
//   lies off the line, so a bad cable or a clipping input is noticed;
// - nothing is saved unless every check passes.
// - every input gets its own scale (O_C keeps one for all four).
// CV1's scale is stored where O_C keeps it, so Phazerville reads it as well; the
// others go into unused fields of the same record (see calibration.h).
#pragma once
#include <stdint.h>

namespace tt {

struct CvCalPoint {
  float volts;  // voltage set on output A
  float raw;    // averaged ADC reading of the input (12-bit, falls as the voltage rises)
};

struct CvCalResult {
  bool ok = false;
  const char *problem = "";   // short reason if not ok (English, shown on the display)
  float counts_per_volt = 0;  // ADC counts per volt (positive)
  float raw_at_zero = 0;      // fitted ADC reading at 0 V
  float worst_mv = 0;         // largest distance of a point from the line, in mV
  uint16_t scale = 0;         // O_C pitch_cv_scale: value * scale / (4096 * 12 * 128) = volts
  // Not ok, but a scale was worked out (Unexpected level, Unsteady reading): the user may
  // take it anyway. Not after No signal.
  bool usable = false;
};

// Fits a straight line through n points (n >= 3) and checks it.
CvCalResult FitCvScale(const CvCalPoint *points, int n);

// The O_C scale for a given number of ADC counts per volt.
uint16_t CvScaleFromCountsPerVolt(float counts_per_volt);

}  // namespace tt
