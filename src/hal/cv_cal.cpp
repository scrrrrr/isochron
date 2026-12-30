// isochron – calibrating the scale of the CV inputs
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "hal/cv_cal.h"

#include <math.h>

namespace tt {

namespace {
// Plausible range: the O_C default is 4096 / 10 V = 409.6 counts per volt.
constexpr float kMinCountsPerVolt = 360.0f;
constexpr float kMaxCountsPerVolt = 460.0f;
constexpr float kMaxWorstMv = 10.0f;  // any point further off the line: refuse
}  // namespace

uint16_t CvScaleFromCountsPerVolt(float counts_per_volt) {
  // volts = value * scale / (4096 * 12 * 128) and value changes by counts_per_volt per volt.
  const float s = (4096.0f * 12.0f * 128.0f) / counts_per_volt;
  return static_cast<uint16_t>(lroundf(s));
}

CvCalResult FitCvScale(const CvCalPoint *p, int n) {
  CvCalResult r;
  if (n < 3) {
    r.problem = "Too few points";
    return r;
  }
  // Least squares: raw = a + b * volts.
  double sv = 0, sr = 0, svv = 0, svr = 0;
  for (int i = 0; i < n; ++i) {
    sv += p[i].volts;
    sr += p[i].raw;
    svv += (double)p[i].volts * p[i].volts;
    svr += (double)p[i].volts * p[i].raw;
  }
  const double den = n * svv - sv * sv;
  if (fabs(den) < 1e-9) {
    r.problem = "Voltages all equal";
    return r;
  }
  const double b = (n * svr - sv * sr) / den;
  const double a = (sr - b * sv) / n;
  r.counts_per_volt = static_cast<float>(-b);  // the reading falls as the voltage rises
  r.raw_at_zero = static_cast<float>(a);
  if (r.counts_per_volt < 1.0f) {
    r.problem = "No signal";
    return r;
  }
  for (int i = 0; i < n; ++i) {
    const double fit = a + b * p[i].volts;
    const float mv = static_cast<float>(fabs(p[i].raw - fit) / r.counts_per_volt * 1000.0);
    if (mv > r.worst_mv) r.worst_mv = mv;
  }
  r.scale = CvScaleFromCountsPerVolt(r.counts_per_volt);
  r.usable = true;
  if (r.counts_per_volt < kMinCountsPerVolt || r.counts_per_volt > kMaxCountsPerVolt) {
    r.problem = "Unexpected level";
    return r;
  }
  if (r.worst_mv > kMaxWorstMv) {
    r.problem = "Unsteady reading";
    return r;
  }
  r.ok = true;
  return r;
}

}  // namespace tt
