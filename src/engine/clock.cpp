// isochron – the master clock
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/clock.h"
#include <math.h>

namespace tt {

namespace {
// Positions closer than this count as equal (floating-point safety margin,
// far below one cycle of any real output).
constexpr double kPosEps = 1e-9;
}  // namespace

// ---------------------------------------------------------------- period filter

bool PeriodFilter::Add(Cycles interval) {
  if (interval <= 0) return false;
  auto push = [this](Cycles v) {
    hist_[head_] = v;
    head_ = (head_ + 1) % kLen;
    if (n_ < kLen) ++n_;
  };
  if (n_ == 0) {
    push(interval);
    return true;
  }
  const double avg = average();
  const double dev = ((double)interval - avg) / avg;
  if (fabs(dev) > 0.2) {
    const int sign = dev > 0 ? 1 : -1;
    if (outliers_ > 0 && sign == outlier_sign_) {
      ++outliers_;
    } else {
      outliers_ = 1;
      outlier_sign_ = sign;
    }
    if (outliers_ >= 2) {  // a real tempo change: start the average afresh
      n_ = 0;
      head_ = 0;
      outliers_ = 0;
      push(interval);
      return true;
    }
    return false;  // a single glitch is ignored
  }
  outliers_ = 0;
  push(interval);
  return true;
}

double PeriodFilter::average() const {
  if (n_ == 0) return 0;
  double sum = 0;
  for (int i = 0; i < n_; ++i) sum += (double)hist_[i];
  return sum / n_;
}

// ---------------------------------------------------------------- clock

void Clock::Init(double cycles_per_second) {
  cps_ = cycles_per_second;
  period_ = 60.0 * cps_ / s_.bpm;
}

// Swing: inside every pair of the Swing Grid note value (a half beat for 1/16), the
// first note takes swing % of the pair and the second the rest. 50 % = straight. Pairs
// of 1/8 to 1/64 lie inside a beat; pairs of 1/4 (two beats) start again at each bar,
// and an odd last beat stays straight. Warp and Unwarp are the same at every pair
// boundary, so they agree at each bar and beat.
bool Clock::SwingPair(double p, double &base, double &len) const {
  len = kSwingGrids[s_.swing_grid % kNumSwingGrids].pair_beats;
  base = 0;
  if (len <= 1.0) return true;
  const double bar = s_.beats_per_bar > 0 ? s_.beats_per_bar : 4;
  base = floor(p / bar) * bar;
  return p - base < 2.0 * floor(bar / 2.0);
}

double Clock::Warp(double p, int swing) const {
  const int sw = swing < 0 ? s_.swing : swing;
  if (sw <= kMinSwing) return p;
  const double s = SwingFraction(sw);
  double base, len;
  if (!SwingPair(p, base, len)) return p;
  const double x = (p - base) / len;
  const double cell = floor(x);
  const double u = x - cell;
  const double w = u < 0.5 ? u * 2.0 * s : s + (u - 0.5) * 2.0 * (1.0 - s);
  return base + (cell + w) * len;
}

double Clock::Unwarp(double w, int swing) const {
  const int sw = swing < 0 ? s_.swing : swing;
  if (sw <= kMinSwing) return w;
  const double s = SwingFraction(sw);
  double base, len;
  if (!SwingPair(w, base, len)) return w;
  const double x = (w - base) / len;
  const double cell = floor(x);
  const double v = x - cell;
  const double u = v < s ? v / (2.0 * s) : 0.5 + (v - s) / (2.0 * (1.0 - s));
  return base + (cell + u) * len;
}

double Clock::BeatsPerPulse() const {
  const ExtRatio &r = kExtRatios[s_.ratio_index % kNumExtRatios];
  return (double)r.mul / ((double)r.div * kExtPpqnValues[s_.ppqn_index % kNumPpqnValues]);
}

void Clock::Rebase(Cycles t, double pos) {
  anchor_ = t - (Cycles)llround(Warp(pos) * period_);
}

void Clock::Configure(const ClockSettings &s, Cycles now) {
  const bool playing = transport_ == Transport::kPlaying;
  const double pos = PosAt(now);
  const bool to_ext = s.source == ClockSource::kExt && s_.source != ClockSource::kExt;
  const bool to_int = s.source == ClockSource::kInt && s_.source != ClockSource::kInt;
  const bool ext_scale_changed = s.ppqn_index != s_.ppqn_index || s.ratio_index != s_.ratio_index;
  const bool timing_changed = s.bpm != s_.bpm || s.swing != s_.swing || s.swing_grid != s_.swing_grid ||
                              (s.beats_per_bar != s_.beats_per_bar && s.swing_grid == 0) || to_int;
  s_ = s;
  if (s_.source == ClockSource::kInt) {
    period_ = 60.0 * cps_ / s_.bpm;
    if (playing && timing_changed) Rebase(now, pos);  // tempo or swing change: carry on from here
    if (to_int) wait_pulse_ = false;
  } else {
    if (to_ext || ext_scale_changed) {
      filter_.Reset();
      meter_.Reset();
      iv_pending_ = false;
      timeout_iv_ = 0;
    }
    if ((to_ext || ext_scale_changed) && playing) {
      // Carry on with the next pulse, which lands on the next whole pulse position
      // (with 1 PPQN: the next beat), so the beats sit on the pulses and not at a
      // fixed offset from them. The outputs start counting afresh from there.
      const double bpp = BeatsPerPulse();
      pulse_pos_ = ceil(Warp(pos) / bpp - 1e-9) * bpp;
      wait_pulse_ = true;
      ++epoch_;
    }
  }
}

void Clock::Start(Cycles now) {
  if (transport_ == Transport::kPlaying) return;
  const bool from_stop = transport_ == Transport::kStopped;
  const double pos = from_stop ? 0.0 : paused_pos_;
  if (from_stop) ++epoch_;
  transport_ = Transport::kPlaying;
  if (s_.source == ClockSource::kInt) {
    period_ = 60.0 * cps_ / s_.bpm;
    Rebase(now, pos);
  } else {
    pulse_pos_ = Warp(pos);
    wait_pulse_ = true;  // the next pulse is this position
  }
}

void Clock::Pause(Cycles now) {
  if (transport_ != Transport::kPlaying) return;
  paused_pos_ = PosAt(now);
  transport_ = Transport::kPaused;
  wait_pulse_ = false;
  reset_at_ = kNever;
  reset_at_pulse_ = false;
}

void Clock::Stop(Cycles now) {
  (void)now;
  transport_ = Transport::kStopped;
  wait_pulse_ = false;
  reset_at_ = kNever;
  reset_at_pulse_ = false;
  stopped_pulses_ = 0;
  paused_pos_ = 0;
}

void Clock::RequestReset(Cycles now) {
  if (transport_ == Transport::kStopped) return;  // already at bar 1
  if (transport_ == Transport::kPaused) {
    paused_pos_ = 0;
    ++epoch_;
    return;
  }
  const double pos = PosAt(now);
  double q = 0;
  switch (s_.reset) {
    case ResetTiming::kNow: q = -1; break;
    case ResetTiming::kNextBeat: q = floor(pos + kPosEps) + 1.0; break;
    case ResetTiming::kNextBar: {
      const double bar = s_.beats_per_bar;
      q = (floor((pos + kPosEps) / bar) + 1.0) * bar;
      break;
    }
  }
  if (s_.source == ClockSource::kInt) {
    if (q < 0) {
      Rebase(now, 0.0);
      ++epoch_;
    } else {
      reset_pos_ = q;
      reset_at_ = TimeOf(q);
    }
  } else {
    // External clock: the reset lands on a pulse (the next one for "Now").
    reset_pos_ = q < 0 ? pulse_pos_ + BeatsPerPulse() : q;
    reset_at_pulse_ = true;
  }
}

void Clock::ExecutePendingReset() {
  if (reset_at_ == kNever) return;
  anchor_ = reset_at_;  // warped position 0 is exactly the reset time
  reset_at_ = kNever;
  ++epoch_;
}

bool Clock::ExtPulse(Cycles t) {
  if (have_pulse_) {
    if (iv_pending_) TakeInterval();  // the previous one, should it still be waiting
    pending_iv_ = t - last_pulse_;
    iv_pending_ = true;
  }
  if (have_pulse_ && filter_.valid() && t - last_pulse_ > (Cycles)llround(2.5 * filter_.average())) meter_.Reset();
  meter_.Add(t);
  have_pulse_ = true;
  last_pulse_ = t;
  if (s_.source != ClockSource::kExt) return false;

  switch (transport_) {
    case Transport::kStopped:
      ++stopped_pulses_;
      if (s_.ext_start == ExtStart::kAuto && stopped_pulses_ >= 2) {
        // Auto start: the second pulse is bar 1, beat 1.
        ++epoch_;
        transport_ = Transport::kPlaying;
        pulse_pos_ = 0;
        wait_pulse_ = false;
        return true;
      }
      return false;
    case Transport::kPaused:
      return false;
    case Transport::kPlaying:
      break;
  }
  if (wait_pulse_) {  // this pulse is the waiting position
    wait_pulse_ = false;
    return true;
  }
  pulse_pos_ += BeatsPerPulse();
  if (reset_at_pulse_ && pulse_pos_ >= reset_pos_ - kPosEps) {
    reset_at_pulse_ = false;
    pulse_pos_ = 0;
    ++epoch_;
  }
  return true;
}

void Clock::TakeInterval() {
  if (!iv_pending_) return;
  iv_pending_ = false;
  const int before = filter_.count();
  if (filter_.Add(pending_iv_) || filter_.valid()) period_ = filter_.average() / BeatsPerPulse();
  if (before > 1 && filter_.count() == 1) meter_.Restart();
  timeout_iv_ = filter_.valid() ? (Cycles)llround(2.5 * filter_.average()) : 0;
}

Cycles Clock::ext_timeout_time() const {
  if (s_.source != ClockSource::kExt || s_.ext_start != ExtStart::kAuto) return kNever;
  if (transport_ != Transport::kPlaying || wait_pulse_ || !filter_.valid()) return kNever;
  // Two expected pulses missing: stop half an interval after the second one.
  // (A pulse whose interval is not averaged yet counts with the previous average.)
  return last_pulse_ + (timeout_iv_ > 0 ? timeout_iv_ : (Cycles)llround(2.5 * filter_.average()));
}

double Clock::PosAt(Cycles t, int swing) const {
  switch (transport_) {
    case Transport::kStopped: return 0.0;
    case Transport::kPaused: return swing < 0 ? paused_pos_ : Unwarp(Warp(paused_pos_), swing);
    case Transport::kPlaying: break;
  }
  if (s_.source == ClockSource::kInt) return Unwarp((double)(t - anchor_) / period_, swing);
  // External clock: the pulses count straight time, like the anchor of the internal
  // clock; swing then works the same with both sources, whatever the PPQN. A swung
  // step that falls on a pulse comes after it by the swing amount.
  if (wait_pulse_ || period_ <= 0) return Unwarp(pulse_pos_, swing);
  double w = pulse_pos_ + (double)(t - last_pulse_) / period_;
  const double limit = pulse_pos_ + BeatsPerPulse();
  if (w > limit) w = limit;
  return Unwarp(w, swing);
}

Cycles Clock::TimeOf(double p, int swing) const {
  if (transport_ != Transport::kPlaying) return kNever;
  if (s_.source == ClockSource::kInt) return anchor_ + (Cycles)llround(Warp(p, swing) * period_);
  if (wait_pulse_) return kNever;
  const double w = Warp(p, swing);
  if (w >= pulse_pos_ + BeatsPerPulse() - kPosEps) return kNever;  // waits for the pulse
  if (w <= pulse_pos_ + kPosEps) return last_pulse_ + (w < pulse_pos_ - kPosEps ? -1 : 0);
  if (period_ <= 0 || !filter_.valid()) return kNever;  // no tempo measured yet: wait for pulses
  return last_pulse_ + (Cycles)llround((w - pulse_pos_) * period_);
}

Cycles Clock::ExpectedTimeOf(double p, int swing) const {
  if (transport_ != Transport::kPlaying) return kNever;
  if (s_.source == ClockSource::kInt) return TimeOf(p, swing);
  if (wait_pulse_ || period_ <= 0 || !filter_.valid()) return kNever;
  return last_pulse_ + (Cycles)llround((Warp(p, swing) - pulse_pos_) * period_);
}

TempoMeter::Result Clock::DisplayTempo(Cycles now) const {
  if (s_.source != ClockSource::kExt) return TempoMeter::Result();
  return meter_.Estimate(now, cps_, BeatsPerPulse());
}

int Clock::display_bpm() const {
  if (s_.source == ClockSource::kInt) return s_.bpm;
  if (!filter_.valid() || period_ <= 0) return 0;
  return (int)lround(60.0 * cps_ / period_);
}

}  // namespace tt
