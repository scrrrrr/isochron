// isochron – tempo of an external clock for the display Copyright
// (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/tempo_meter.h"
#include <math.h>

namespace tt {

void TempoMeter::Reset() {
  since_ = 0;
  ++seq_;
  n_ = 0;
  head_ = 0;
  ++seq_;
}

void TempoMeter::Add(Cycles t) {
  ++seq_;
  t_[head_] = t;
  head_ = (head_ + 1) % kLen;
  if (n_ < kLen) n_ = n_ + 1;
  ++seq_;
}

void TempoMeter::Restart() {
  ++seq_;
  if (n_ > 2) n_ = 2;
  ++seq_;
}

namespace {
struct Fit {
  bool ok = false;
  double slope = 0;    // cycles per pulse
  double sigma_t = 0;  // scatter of the stamps around the line (cycles)
  double sxx = 0;
};
// Least squares through (k, t_k - t_0) for the stamps c[a] .. c[b - 1].
Fit LineFit(const Cycles *c, int a, int b) {
  Fit f;
  const int m = b - a;
  if (m < 3) return f;
  double sx = 0, sy = 0;
  for (int k = 0; k < m; ++k) {
    sx += k;
    sy += (double)(c[a + k] - c[a]);
  }
  const double mx = sx / m, my = sy / m;
  double sxx = 0, sxy = 0;
  for (int k = 0; k < m; ++k) {
    const double dx = k - mx, dy = (double)(c[a + k] - c[a]) - my;
    sxx += dx * dx;
    sxy += dx * dy;
  }
  if (sxx <= 0) return f;
  const double slope = sxy / sxx;
  if (slope <= 0) return f;
  double ss = 0;
  for (int k = 0; k < m; ++k) {
    const double e = (double)(c[a + k] - c[a]) - (my + slope * (k - mx));
    ss += e * e;
  }
  f.ok = true;
  f.slope = slope;
  f.sigma_t = sqrt(ss / (m > 2 ? m - 2 : 1));
  f.sxx = sxx;
  return f;
}
}  // namespace

TempoMeter::Result TempoMeter::Estimate(Cycles now, double cps, double beats_per_pulse, double window_s) const {
  Result r;
  Cycles c[kLen];
  int n = 0;
  for (int attempt = 0; attempt < 8; ++attempt) {
    const uint32_t s1 = seq_;
    if (s1 & 1u) continue;
    n = n_;
    const int head = head_;
    for (int i = 0; i < n; ++i) c[i] = t_[(head - n + i + kLen) % kLen];
    if (seq_ == s1) break;
    n = 0;
  }
  (void)now;
  if (n < 2 || cps <= 0 || beats_per_pulse <= 0) return r;
  // The window: the pulses of the last window_s before the newest one, none from before
  // a tempo change found earlier.
  const Cycles last = c[n - 1];
  Cycles span = (Cycles)(window_s * cps);
  if (8 * (last - c[n - 2]) > span) span = 8 * (last - c[n - 2]);
  int first = 0;
  while (first < n - 1 && (last - c[first] > span || c[first] < since_)) ++first;
  // Tempo change: a line through the older half of the window predicts where the newest
  // pulse should be. If it is further off than the scatter of the stamps allows (6
  // sigma, with the line's own uncertainty), the tempo has changed: the stamps from
  // where the newer pulses leave the line are kept, the older ones dropped – here and in
  // every later reading – so the new tempo shows at once instead of gliding over the
  // whole window.
  if (n - first >= 10) {
    const int mh = (n - first) / 2;
    const Fit h = LineFit(c, first, first + mh);
    if (h.ok) {
      const double mx = (mh - 1) / 2.0;
      double my = 0;
      for (int k = 0; k < mh; ++k) my += (double)(c[first + k] - c[first]);
      my /= mh;
      const double ss = h.sigma_t / sqrt(h.sxx);
      auto off = [&](int k) {
        const double d = k - first - mx;
        const double e = (double)(c[k] - c[first]) - (my + h.slope * d);
        double tol = 6.0 * sqrt(h.sigma_t * h.sigma_t + ss * ss * d * d);
        if (tol < 0.001 * h.slope) tol = 0.001 * h.slope;
        return fabs(e) / tol;
      };
      if (off(n - 1) > 1.0) {
        int k = n - 1;
        while (k > first + mh && off(k - 1) > 0.5) --k;
        since_ = c[k - 1];
        first = k - 1;
      }
    }
  }
  const int m = n - first;
  if (m < 5) return r;
  const Fit f = LineFit(c, first, n);
  if (!f.ok) return r;
  const double sigma_slope = f.sigma_t / sqrt(f.sxx);
  const double bpm = 60.0 * cps * beats_per_pulse / f.slope;
  r.valid = true;
  r.bpm10 = (int)lround(bpm * 10.0);
  r.spread = (float)(bpm * sigma_slope / f.slope);
  r.tenths = 2.0 * r.spread < 0.1;
  return r;
}

}  // namespace tt
