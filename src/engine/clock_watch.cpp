// isochron – clock check
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/clock_watch.h"
#include <math.h>

namespace tt {

namespace {
// Straight line y = a + b x through n points by least squares; returns false if
// the x values do not spread.
bool FitLine(const double *x, const double *y, int n, double &a, double &b) {
  if (n < 2) return false;
  double sx = 0, sy = 0;
  for (int i = 0; i < n; ++i) { sx += x[i]; sy += y[i]; }
  const double mx = sx / n, my = sy / n;
  double sxx = 0, sxy = 0;
  for (int i = 0; i < n; ++i) {
    sxx += (x[i] - mx) * (x[i] - mx);
    sxy += (x[i] - mx) * (y[i] - my);
  }
  if (sxx <= 0) return false;
  // Did i mention that i just love my HMO2024 for finding obscure stuff?
  b = sxy / sxx;
  a = my - b * mx;
  return true;
}
}  // namespace

void ClockWatch::Reset() { reset_ = true; }

void ClockWatch::Restart() {
  iv_n_ = iv_head_ = 0;
  stray_ = 0;
  beat_sum_ = 0;
  beat_pulses_ = 0;
  beat_n_ = beat_head_ = 0;
  t_run_ = 0;
  beats_ = 0;
  seg_n_ = 0;
}

// A step in the tempo: the last kStepBeats beats all longer (or all shorter) than the
// beats of this part before them lead to expect – a line through their lengths, so a
// steady slowing or speeding up is expected too – by more than 0.1 % and four times
// their spread around that line. A slow drift does not do that: it stays one part and
// shows as a bow.
// If you get my drift. Pun very intended. And i'm impressed that you are actually reading this.
void ClockWatch::CheckStep() {
  const uint32_t part = beats_ - PartStart();
  if (part < kStepBeats + 8) return;  // 8 beats of the old tempo to compare with
  int n = (int)part - kStepBeats;
  if (n > kAvgBeats) n = kAvgBeats;
  auto beat = [&](int back) { return beat_[(beat_head_ - 1 - back + 2 * kBeats) % kBeats]; };
  double x[kAvgBeats], y[kAvgBeats];
  for (int i = 0; i < n; ++i) {
    x[i] = i - n;
    y[i] = beat(kStepBeats + n - 1 - i);
  }
  double a = 0, b = 0;
  if (!FitLine(x, y, n, a, b)) return;
  double q = 0;
  for (int i = 0; i < n; ++i) q += (y[i] - (a + b * x[i])) * (y[i] - (a + b * x[i]));
  const double sd = sqrt(q / (n - 2));
  const double lim = fmax(0.001 * a, 4 * sd);
  int up = 0, down = 0;
  for (int i = 0; i < kStepBeats; ++i) {
    const double d = beat(kStepBeats - 1 - i) - (a + b * i);
    up += d > lim;
    down += d < -lim;
  }
  if (up < kStepBeats && down < kStepBeats) return;
  // Where the new part begins: the beat in which the tempo changed is partly old and
  // partly new; its end already lies on the new tempo's line. Take the start (the first
  // of the last beats, or the one before it) that lets two lines fit the end times best.
  auto end = [&](int back) { return beat_end_[(beat_head_ - 1 - back + 2 * kBeats) % kBeats]; };
  auto sse = [&](int from, int to) {
    double xs[kAvgBeats + kStepBeats + 1], ts[kAvgBeats + kStepBeats + 1];
    int m = 0;
    for (int i = from; i >= to; --i, ++m) { xs[m] = m; ts[m] = end(i); }
    double a2 = 0, b2 = 0;
    if (m < 2 || !FitLine(xs, ts, m, a2, b2)) return 0.0;
    double e = 0;
    for (int i = 0; i < m; ++i) e += (ts[i] - (a2 + b2 * xs[i])) * (ts[i] - (a2 + b2 * xs[i]));
    return e;
  };
  int first = kStepBeats - 1;  // beats back of the first beat of the new part
  const int old_far = kStepBeats + n - 1;
  if (sse(old_far, kStepBeats + 1) + sse(kStepBeats, 0) < sse(old_far, kStepBeats) + sse(kStepBeats - 1, 0))
    first = kStepBeats;
  if (seg_n_ == kMaxSegs) {
    for (int i = 1; i < kMaxSegs; ++i) seg_[i - 1] = seg_[i];
    --seg_n_;
  }
  seg_[seg_n_++] = beats_ - 1 - first;
}

void ClockWatch::Accept(double iv) {
  iv_[iv_head_] = iv;
  iv_head_ = (iv_head_ + 1) % (kJitterBeats * ppqn_);
  if (iv_n_ < kJitterBeats * ppqn_) ++iv_n_;
  t_run_ += iv / cps_;
  beat_sum_ += iv;
  if (++beat_pulses_ >= ppqn_) {
    beat_[beat_head_] = beat_sum_;
    beat_end_[beat_head_] = t_run_;
    beat_head_ = (beat_head_ + 1) % kBeats;
    if (beat_n_ < kBeats) ++beat_n_;
    ++beats_;
    beat_sum_ = 0;
    beat_pulses_ = 0;
    CheckStep();
  }
}

// One pulse interval. A single interval far off (more than 5 % and 4 std. dev.) is
// left out and replaced by the average; two in a row off to the same side mean a
// new tempo: start again. Two off to opposite sides are one pulse out of place:
// both count as their mean, so the beats stay in step.
void ClockWatch::Interval(Cycles c) {
  if (c <= 0) return;
  const double iv = (double)c;
  if (iv_n_ == 0) {
    stray_ = 0;
    Accept(iv);
    return;
  }
  double sum = 0;
  for (int i = 0; i < iv_n_; ++i) sum += iv_[i];
  const double ref = sum / iv_n_;
  double sd = 0;
  if (iv_n_ >= 3) {
    double q = 0;
    for (int i = 0; i < iv_n_; ++i) q += (iv_[i] - ref) * (iv_[i] - ref);
    sd = sqrt(q / (iv_n_ - 1));
  }
  const double dev = iv - ref;
  const bool off = fabs(dev) > 0.05 * ref && fabs(dev) > 4 * sd;
  if (!off) {
    if (stray_ != 0) Accept(ref);
    stray_ = 0;
    Accept(iv);
  } else if (stray_ == 0) {
    stray_ = iv;
  } else if ((stray_ > ref) == (iv > ref)) {
    Restart();
    Accept(iv);
  } else {
    const double m = 0.5 * (stray_ + iv);
    stray_ = 0;
    Accept(m);
    Accept(m);
  }
}

const ClockWatch::View &ClockWatch::Update(Cycles now, double cps, int ppqn) {
  if (ppqn < 1) ppqn = 1;
  if (ppqn > kMaxPpqn) ppqn = kMaxPpqn;
  if (ppqn != ppqn_ || cps != cps_) {
    ppqn_ = ppqn;
    cps_ = cps;
    Restart();
  }
  const uint32_t c = count_;
  if (reset_) {
    reset_ = false;
    done_ = c;
    have_last_ = false;
    Restart();
  }
  if (c - done_ > (uint32_t)kStamps) {
    done_ = c - kStamps;
    have_last_ = false;
    Restart();
  }
  while (done_ != c) {
    const Cycles t = stamps_[done_ % kStamps];
    if (have_last_) Interval(t - last_);
    last_ = t;
    have_last_ = true;
    ++done_;
  }
  Evaluate(now);
  return view_;
}

void ClockWatch::Evaluate(Cycles now) {
  View &v = view_;
  double mean_iv = 0;
  for (int i = 0; i < iv_n_; ++i) mean_iv += iv_[i];
  if (iv_n_) mean_iv /= iv_n_;
  // No pulse for three intervals (2 s before the first interval): no clock.
  if (have_last_) {
    const double limit = iv_n_ ? 3 * mean_iv : 2 * cps_;
    if ((double)(now - last_) > limit) {
      have_last_ = false;
      Restart();
    }
  }
  if (!have_last_ || (iv_n_ == 0 && beat_n_ == 0)) {
    v = View();
    return;
  }
  v.valid = true;
  // Tempo: the last beats (up to kAvgBeats) of the newest part, so a step shows at once;
  // before the first beat the intervals.
  int k = beat_n_ < kAvgBeats ? beat_n_ : kAvgBeats;
  const int in_part = (int)(beats_ - PartStart()) - (seg_n_ ? 1 : 0);
  if (k > in_part) k = in_part > 0 ? in_part : 1;
  if (k >= 1) {
    double s = 0;
    for (int i = 0; i < k; ++i) s += beat_[(beat_head_ - 1 - i + kBeats) % kBeats];
    const double b = s / k;
    v.bpm = 60.0 * cps_ / b;
    v.decimals = 0;
    if (k >= 2) {
      double q = 0;
      for (int i = 0; i < k; ++i) {
        const double d = beat_[(beat_head_ - 1 - i + kBeats) % kBeats] - b;
        q += d * d;
      }
      const double u = v.bpm * sqrt(q / (k - 1)) / sqrt((double)k) / b;  // std. error, BPM
      v.decimals = u < 0.0025 ? 2 : u < 0.025 ? 1 : 0;
    }
  } else {
    v.bpm = 60.0 * cps_ / (mean_iv * ppqn_);
    v.decimals = 0;
  }
  // Jitter: the intervals of the last beats around a straight line (so a slow drift
  // does not count as jitter), in % of the interval.
  v.jitter_ok = iv_n_ >= 3;
  if (v.jitter_ok) {
    double x[kJitterBeats * kMaxPpqn], y[kJitterBeats * kMaxPpqn];
    const int cap = kJitterBeats * ppqn_;
    const int first = iv_n_ < cap ? 0 : iv_head_;
    for (int i = 0; i < iv_n_; ++i) {
      x[i] = i;
      y[i] = iv_[(first + i) % cap];
    }
    double a = mean_iv, bb = 0;
    FitLine(x, y, iv_n_, a, bb);
    double q = 0;
    for (int i = 0; i < iv_n_; ++i) {
      const double r = y[i] - (a + bb * x[i]);
      q += r * r;
    }
    const double sd = sqrt(q / (iv_n_ - 2));  // cycles
    v.jitter_pct = 100.0 * sd / mean_iv;
    v.jitter_ms = 1000.0 * sd / cps_;
  } else {
    v.jitter_pct = 0;
    v.jitter_ms = 0;
  }
  // Drift as time: the last kChartBeats beats against a straight clock, the line
  // through their end times; dev[] in ms, drift = the largest of them.
  const int m = beat_n_ < kChartBeats ? beat_n_ : kChartBeats;
  const int first = (beat_n_ < kBeats ? 0 : beat_head_) + (beat_n_ - m);
  double xi[kChartBeats], ti[kChartBeats];
  for (int i = 0; i < m; ++i) {
    xi[i] = i;
    ti[i] = beat_end_[(first + i) % kBeats];
  }
  // The parts in the chart, each with its own line; beat i of the chart is beat number
  // beats_ - m + i of the run.
  int start[kMaxSegs + 1], np = 0;
  start[np++] = 0;
  v.nseg = 0;
  for (int j = 0; j < seg_n_; ++j) {
    const int i = (int)seg_[j] - (int)(beats_ - m);
    if (i <= 0) continue;
    start[np++] = i;
    v.seg[v.nseg++] = i;
  }
  v.drift_ok = m >= 8;
  v.n = m;
  v.drift_ms = 0;
  for (int p = 0; p < np; ++p) {
    const int i0 = start[p], i1 = p + 1 < np ? start[p + 1] : m;
    double a = 0, b = 0;
    const bool fit = v.drift_ok && i1 - i0 >= kStepBeats && FitLine(xi + i0, ti + i0, i1 - i0, a, b);
    for (int i = i0; i < i1; ++i) {
      const double o = fit ? (ti[i] - (a + b * xi[i])) * 1000.0 : 0.0;
      v.dev[i] = (float)o;
      if (p == np - 1 && fabs(o) > v.drift_ms) v.drift_ms = fabs(o);
    }
  }
}

}  // namespace tt
