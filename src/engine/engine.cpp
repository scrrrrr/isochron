// isochron – the output engine
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/engine.h"
#include "engine/fastmath.h"
#include <math.h>

namespace tt {

bool OutputConfig::operator==(const OutputConfig &o) const {
  return mode == o.mode && division == o.division && phase == o.phase && width == o.width &&
         pulse_ms == o.pulse_ms && level == o.level && offset == o.offset && range == o.range &&
         trig_source == o.trig_source && trig_length == o.trig_length && mute == o.mute &&
         steps == o.steps && hits == o.hits && rests == o.rests && ghosts == o.ghosts && pattern == o.pattern &&
         rotate == o.rotate && probability == o.probability && shape == o.shape && invert == o.invert &&
         smooth == o.smooth && ratchet == o.ratchet && spacing == o.spacing &&
         humanise == o.humanise && cohesion == o.cohesion && scale == o.scale && root == o.root && qmask == o.qmask && swing == o.swing;
}

int RatchetFit(int ratchet, double step_us) {
  if (ratchet > kMaxRatchet) ratchet = kMaxRatchet;
  if (ratchet <= 1) return 1;
  const int fit = (int)(step_us / kMinRatchetPartUs);
  return ratchet > fit ? (fit < 1 ? 1 : fit) : ratchet;
}

bool RatchetGated(const OutputConfig &c) {
  for (const Route &r : c.mod)
    if (r.source != ModSource::kOff && r.kind == TargetKind::kTrigger &&
        r.target == (uint8_t)TriggerAction::kRatchet)
      return true;
  return false;
}

// Base index of step i within the pattern (Rotate moves the base pattern along
// Steps + Rests); -1 for a rest.
int EuclidBase(const OutputConfig &c, int i) {
  const int len = EuclidLength(c);
  if (len <= 0 || c.steps == 0) return -1;
  const int b = ((i - c.rotate) % len + len) % len;
  return b < c.steps ? b : -1;
}

namespace {
// Björklund: start with 'hits' groups "1" and 'steps − hits' groups "0"; append
// one remainder group to each leading group until at most one remainder is left.
// All leading groups are alike, and so are all remainders, so two (pattern,
// length, count) triples carry the whole state. Bit order: bit 0 = first step.
constexpr uint32_t Bjorklund(int steps, int hits) {
  if (hits <= 0) return 0;
  if (hits >= steps) return steps >= 32 ? 0xFFFFFFFFu : (1u << steps) - 1;
  uint32_t a = 1, b = 0;
  int la = 1, lb = 1, na = hits, nb = steps - hits;
  while (nb > 1) {
    const int m = na < nb ? na : nb;
    const uint32_t ab = a | (b << la);
    const int lab = la + lb;
    if (na > nb) {
      b = a; lb = la; nb = na - m;
    } else {
      nb -= m;
    }
    a = ab; la = lab; na = m;
  }
  uint32_t out = 0;
  int pos = 0;
  for (int i = 0; i < na; ++i, pos += la) out |= a << pos;
  for (int i = 0; i < nb; ++i, pos += lb) out |= b << pos;
  return out;
}

struct MaskTable {
  uint32_t m[kMaxEuclidSteps + 1][kMaxEuclidSteps + 1] = {};
  constexpr MaskTable() {
    for (int st = 1; st <= kMaxEuclidSteps; ++st)
      for (int h = 0; h <= st; ++h) m[st][h] = Bjorklund(st, h);
  }
};
constexpr MaskTable kMasks;
}  // namespace

uint32_t EuclidMask(int steps, int hits) {
  if (steps < 1 || steps > kMaxEuclidSteps) return 0;
  if (hits < 0) hits = 0;
  if (hits > steps) hits = steps;
  return kMasks.m[steps][hits];
}

bool EuclidHit(const OutputConfig &c, int i) {
  const int b = EuclidBase(c, i);
  if (b < 0) return false;
  if (c.mode == OutputMode::kStep) return c.pattern >> b & 1u;
  return EuclidMask(c.steps, c.hits) >> b & 1u;
}

bool EuclidRest(const OutputConfig &c, int i) { return EuclidBase(c, i) < 0; }

void DefaultOutputs(OutputConfig out[kNumOutputs]) {
  static const char *const kDiv[kNumOutputs] = {"\xC3\x97" "1", "\xC3\x97" "2", "\xC3\x97" "4", "\xC3\xB7" "4"};
  for (int n = 0; n < kNumOutputs; ++n) {
    out[n] = OutputConfig();
    out[n].division = (uint8_t)DivisionIndex(kDiv[n]);
  }
  out[3].mode = OutputMode::kBarTrigger;
}

void Engine::Init(double cycles_per_second) {
  cps_ = cycles_per_second;
  wave_base_ = Us(kWaveTickUs) / kWaveTickDivs;
  wave_guard_ = Us(kWaveGuardUs);
  clock_.Init(cps_);
  DefaultOutputs(cfg_);
  for (int n = 0; n < kNumOutputs; ++n) {
    st_[n] = State();
    UpdateVoltage(n);
  }
  dirty_ = true;
}

double Engine::StepCycles(int n) const {
  if (cfg_[n].mode == OutputMode::kBarTrigger) return clock_.period() * BarBeats();
  const Division &d = kDivisions[cfg_[n].division % kNumDivisionSteps];
  return clock_.period() * d.beats / d.steps;
}

Cycles Engine::ClockHold(int n) const {
  const OutputConfig &c = cfg_[n];
  if (c.mode == OutputMode::kTrigger) return TriggerHold(n);
  if (GlidingShape(c.shape)) return kNever;
  const bool bar = c.mode == OutputMode::kBarTrigger;
  const int parts = st_[n].rat_n;
  if (!bar && c.width >= 100 && parts <= 1) return kNever;  // stays high
  const double step = StepCycles(n) * PartsSpan(n) / parts;
  const double min_pulse = (double)Us(kMinPulseUs), gap = (double)Us(kMinGapUs);
  double h = bar ? (double)Us(c.pulse_ms * 1000u) : step * (c.width > 100 ? 100 : c.width) / 100.0;
  if (step < min_pulse + gap) {
    h = step / 2;  // very fast: half and half
  } else {
    if (h < min_pulse) h = min_pulse;
    if (h > step - gap) h = step - gap;
  }
  return (Cycles)llround(h);
}

double Engine::TrigLen(int n) const {
  const TrigLength &l = kTrigLengths[cfg_[n].trig_length % kNumTrigLengths];
  return clock_.period() * l.beats / l.per;
}

Cycles Engine::TriggerHold(int n) const {
  const OutputConfig &c = cfg_[n];
  const int parts = st_[n].rat_n;
  const double len = TrigLen(n) * PartsSpan(n) / parts;
  double h = c.width >= 100 || GlidingShape(c.shape) ? len : len * c.width / 100.0;
  if (parts > 1 && !GlidingShape(c.shape) && h > len - (double)Us(kMinGapUs)) h = len - (double)Us(kMinGapUs);
  if (h < (double)Us(kMinPulseUs)) h = (double)Us(kMinPulseUs);
  return (Cycles)llround(h);
}

int Engine::RatchetParts(int n, double step_cycles) const {
  const OutputConfig &c = cfg_[n];
  if (c.ratchet <= 1 || !TakesRatchet(c.mode, c.shape)) return 1;
  if (RatchetGated(c) && !st_[n].rat_gate) return 1;
  return RatchetFit(c.ratchet, step_cycles * c.spacing / 100.0 * 1e6 / cps_);
}

// Humanise: each step as a whole moves by an offset from a bounded random walk. Limit: 50
// ms × Amount, at most a quarter of the step; per step the walk moves by up to a quarter
// of the limit, clamped the same on both sides. The offset is added to the planned times
// only, never to the anchor, so nothing adds up against the clock. Internal clock only;
// Amount 0 % or Off: exactly as without.
bool Engine::Humanising(int n) const {
  const OutputConfig &c = cfg_[n];
  return c.humanise > 0 && !clock_.external() &&
         (c.mode == OutputMode::kClock || PatternMode(c.mode));
}

void Engine::HumaniseReset(int n) {
  State &s = st_[n];
  s.hum_w = 0;
  s.hum_k = -1;
  s.hum_next = s.hum_cur = 0;
  s.hum_rng = 0x9E3779B9u * (uint32_t)(n + 1) ^ 0x2545F491u;
}

// Cohesion: one walk for all outputs, hung on the clock position rather than on an output's
// steps, so hits at the same moment read the same value whatever their division. It moves
// once per grid point like an output's own walk moves once per step, and depends only on
// the grid point (worked out in order from the start), not on which output asks first.
float Engine::CohesionShared(double pos) {
  if (coh_epoch_ != clock_.epoch()) {
    coh_epoch_ = clock_.epoch();
    coh_hi_ = 0;
    coh_w_[0] = 0;
    coh_rng_ = 0x6A09E667u;
  }
  if (pos < 0) pos = 0;
  const double g = pos / kCohesionGridBeats;
  const int64_t i0 = (int64_t)g;
  const int64_t want = i0 + 1;
  if (want - coh_hi_ > kCohesionRing) {
    // Far ahead (Cohesion or Humanise was off for a long time): no long catch-up in the
    // planning; the walk goes on from where it was, with numbers of its own for this point.
    coh_rng_ ^= (uint32_t)(want * 2654435761u);
    const float last = coh_w_[coh_hi_ % kCohesionRing];
    coh_hi_ = want - 1;
    coh_w_[coh_hi_ % kCohesionRing] = last;
  }
  while (coh_hi_ < want) {
    uint32_t x = coh_rng_ ? coh_rng_ : 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    coh_rng_ = x;
    const float u = (float)(x >> 8) / 8388607.5f - 1.0f;
    float w = coh_w_[coh_hi_ % kCohesionRing] + u * 0.25f;
    if (w > 1.0f) w = 1.0f;
    if (w < -1.0f) w = -1.0f;
    ++coh_hi_;
    coh_w_[coh_hi_ % kCohesionRing] = w;
  }
  int64_t a = i0;
  if (a < coh_hi_ - (kCohesionRing - 1)) a = coh_hi_ - (kCohesionRing - 1);
  const int64_t b = a + 1 <= coh_hi_ ? a + 1 : a;
  const float f = a == i0 ? (float)(g - (double)i0) : 0.0f;
  return coh_w_[a % kCohesionRing] * (1.0f - f) + coh_w_[b % kCohesionRing] * f;
}

Cycles Engine::HumaniseOffset(int n, int64_t k, double pos) {
  State &s = st_[n];
  if (!Humanising(n)) {
    // No offset, but the random numbers run on from where they were: turned on again
    // (a CV on Humanise), the walk takes a new course. Start and Reset begin it anew.
    s.hum_w = 0;
    s.hum_k = -1;
    s.hum_next = s.hum_cur = 0;
    return 0;
  }
  if (k != s.hum_k) {
    s.hum_k = k;
    uint32_t x = s.hum_rng ? s.hum_rng : 1u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s.hum_rng = x;
    const float u = (float)(x >> 8) / 8388607.5f - 1.0f;
    float w = s.hum_w + u * 0.25f;
    if (w > 1.0f) w = 1.0f;
    if (w < -1.0f) w = -1.0f;
    s.hum_w = w;
  }
  double lim = HumaniseLimitMs(cfg_[n].humanise) * 1e-3 * cps_;
  const double quarter = StepCycles(n) * 0.25;
  if (lim > quarter) lim = quarter;
  float w = s.hum_w;
  if (cfg_[n].cohesion > 0) {  // Cohesion: part shared walk, part own; 0 % exactly as without
    float ws, wo;
    CohesionWeights(cfg_[n].cohesion, &ws, &wo);
    w = ws * CohesionShared(pos) + wo * s.hum_w;
    if (w > 1.0f) w = 1.0f;
    if (w < -1.0f) w = -1.0f;
  }
  return (Cycles)llround(w * lim);
}

void Engine::BeginParts(int n, double step_cycles) {
  State &s = st_[n];
  s.rat_j = 0;
  s.rat_sp = cfg_[n].spacing;
  s.rat_n = (uint8_t)RatchetParts(n, step_cycles);
}

// The form at phase p (0 … 1 of the step), 0 … 1. Triangle: Width is the place
// of the peak (0 % falling ramp, 50 % triangle, 100 % rising ramp). Sine starts
// at the bottom. S&H holds the value drawn at the start of the step; Smooth
// Random glides from the last value to it over the whole step.
namespace {
static inline float EaseF(float x) { return 0.5f - 0.5f * CosTurn(0.5f * (x < 0 ? 0 : x > 1 ? 1 : x)); }
}  // namespace

static inline float SmoothRandomF(float p, float g, float v0, float v1, float v2, float v3) {
  const float lin = v1 + (v2 - v1) * p;
  const float p2 = p * p, p3 = p2 * p;
  const float cr = 0.5f * (2 * v1 + (v2 - v0) * p + (2 * v0 - 5 * v1 + 4 * v2 - v3) * p2 +
                           (3 * v1 - v0 - 3 * v2 + v3) * p3);
  const float v = (1.0f - g) * lin + g * cr;
  return v < 0 ? 0 : v > 1 ? 1 : v;
}
double SmoothRandom(double p, double g, double v0, double v1, double v2, double v3) {
  return SmoothRandomF((float)p, (float)g, (float)v0, (float)v1, (float)v2, (float)v3);
}

double WaveValue(const OutputConfig &c, double pd, uint16_t sh, uint16_t sh_prev, int32_t sh_pp,
                 int32_t sh_next) {
  float p = (float)pd;
  if (p < 0) p = 0;
  if (p > 1) p = 1;
  const float w = c.width / 100.0f;
  constexpr float kU = 1.0f / 65535.0f;
  switch (c.shape) {
    case WaveShape::kSoftPulse: {
      float e = 0.1f;
      if (e > w) e = w;
      if (e > 1 - w) e = 1 - w;
      if (e <= 0) return p < w ? 1.0 : 0.0;
      return p < w ? EaseF(p / e) : 1.0f - EaseF((p - w) / e);
    }
    case WaveShape::kTriangle:
      if (w <= 0) return 1.0f - p;
      if (w >= 1) return p;
      return p < w ? p / w : (1.0f - p) / (1.0f - w);
    case WaveShape::kTrapezoid: {
      const float r = (1.0f - w) / 2;
      if (r <= 0) return 1.0;
      return p < r ? p / r : p < r + w ? 1.0f : (1.0f - p) / r;
    }
    case WaveShape::kSine: return 0.5f - 0.5f * CosTurn(p);
    case WaveShape::kArch: return SinTurn(0.5f * p);
    case WaveShape::kExpEnv: {
      constexpr float kA = 0.02f;
      if (p < kA) return p / kA;
      const float d = w < 0.01f ? 0.01f : w;
      return expf(-5.0f * (p - kA) / d);
    }
    case WaveShape::kLogEnv: {
      const float d = w < 0.01f ? 0.01f : w;
      if (p < d) return (1.0f - expf(-4.0f * p / d)) / (1.0f - 0.018315639f);
      const float f = 1.0f - (p - d) / 0.05f;
      return f > 0 ? f : 0.0f;
    }
    case WaveShape::kSampleHold: return sh * kU;
    case WaveShape::kSmoothRandom: {
      const float v0 = (sh_pp < 0 ? sh_prev : sh_pp) * kU, v3 = (sh_next < 0 ? sh : sh_next) * kU;
      return SmoothRandomF(p, c.smooth / 100.0f, v0, sh_prev * kU, sh * kU, v3);
    }
    case WaveShape::kPulse: break;
  }
  return 1.0;
}

bool Engine::Waving(int n) const {
  const OutputConfig &c = cfg_[n];
  return GlidingShape(c.shape) && TakesShape(c.mode);
}

// A form that moves now and so is refreshed: S&H holds its value for the step, and a
// clocked form stands still while the transport is paused (External Trigger runs on).
bool Engine::Refreshing(int n) const {
  if (!st_[n].sig || st_[n].hold || !Waving(n) || !RefreshedShape(cfg_[n].shape)) return false;
  return cfg_[n].mode == OutputMode::kTrigger || clock_.transport() == Transport::kPlaying;
}

// Where in its step (or in Length, Mode External Trigger) the output is at t.
// Clock, Euclidean, Bar Trigger: from the clock position, so the form follows an
// external clock without jumps and stands still while paused.
double Engine::WavePhase(int n, Cycles t) const {
  const OutputConfig &c = cfg_[n];
  const State &s = st_[n];
  if (c.mode == OutputMode::kTrigger) {
    const double len = (double)TriggerHold(n);
    return len > 0 ? (double)(t - s.rise_t) / len : 0;
  }
  const bool bar = c.mode == OutputMode::kBarTrigger;
  const Division &d = kDivisions[c.division % kNumDivisionSteps];
  const double r = bar ? 1.0 / BarBeats() : (double)d.steps / d.beats;
  const double phi = bar ? 0.0 : c.phase / 100.0;
  double pos;
  if (s.hum_cur != 0) {
    pos = clock_.PosAt(t - s.hum_cur, OutSwing(c));
  } else if (pos_cached_ && OutSwing(c) < 0) {
    pos = pos_cache_;
  } else {
    pos = clock_.PosAt(t, OutSwing(c));
  }
  if (s.retrig) {
    const double q = (pos - s.retrig_pos) * r;
    return q < 0 ? 0 : q >= 1 ? 1 : q;
  }
  const double x = pos * r - phi;
  double p = s.last_k >= 0 ? x - (double)s.last_k : x - floor(x);
  if (s.rat_n > 1) p = p * s.rat_n * 100.0 / s.rat_sp - s.rat_j;
  return p < 0 ? 0 : p >= 1 ? 1 : p;
}

// S&H and Smooth Random: the value of the step that starts now.
void Engine::NewRandom(int n) {
  const WaveShape sh = cfg_[n].shape;
  if (sh != WaveShape::kSampleHold && sh != WaveShape::kSmoothRandom) return;
  rng_wave_ ^= rng_wave_ << 13;
  rng_wave_ ^= rng_wave_ >> 17;
  rng_wave_ ^= rng_wave_ << 5;
  State &s = st_[n];
  const uint16_t r = (uint16_t)(rng_wave_ >> 16);
  if (!s.sh_ready) {
    s.sh_pp = s.sh_prev = s.sh = r;
    rng_wave_ ^= rng_wave_ << 13;
    rng_wave_ ^= rng_wave_ >> 17;
    rng_wave_ ^= rng_wave_ << 5;
    s.sh_next = (uint16_t)(rng_wave_ >> 16);
    s.sh_ready = true;
    return;
  }
  s.sh_pp = s.sh_prev;
  s.sh_prev = s.sh;
  s.sh = s.sh_next;
  s.sh_next = r;
}

// About 256 refreshes per step, as 125 us × 1, 2 or 4.
Cycles Engine::WaveInterval(int n) const {
  const OutputConfig &c = cfg_[n];
  const double step = c.mode == OutputMode::kTrigger ? (double)TriggerHold(n) : StepCycles(n) * PartsSpan(n) / st_[n].rat_n;
  const double want = step / kWavePointsPerStep;
  int div = kWaveTickDivs;
  while (div > 1 && (double)(div * wave_base_) > want) div /= 2;
  return div * wave_base_;
}

// Refreshes the forms that are due (called from Process). The next tick is the
// earliest output due, so outputs at the same rate share one interrupt.
void Engine::TickWaves(Cycles now) {
  if (now < wave_next_) return;
  vt_ = now;
  Cycles next = kNever;
  bool any = false;
  pos_cached_ = false;
  for (int n = 0; n < kNumOutputs; ++n) {
    if (!Refreshing(n)) continue;
    if (now >= wave_out_next_[n]) {
      if (!pos_cached_ && cfg_[n].mode != OutputMode::kTrigger) {
        pos_cache_ = clock_.PosAt(now);
        pos_cached_ = true;
      }
      UpdateVoltage(n);
      any = true;
      const Cycles iv = WaveInterval(n);
      Cycles t = wave_out_next_[n] + iv;
      if (t <= now || iv != wave_iv_[n]) t = (now / iv + 1) * iv;
      wave_iv_[n] = iv;
      wave_out_next_[n] = t;
    }
    if (wave_out_next_[n] < next) next = wave_out_next_[n];
  }
  pos_cached_ = false;
  if (any) ++wave_refreshes_;
  wave_next_ = next == kNever ? now + kWaveTickDivs * wave_base_ : next;
}

void Engine::UpdateVoltage(int n, float phase) {
  const OutputConfig &c = cfg_[n];
  int v = 0;
  if (!zero_ && c.mode != OutputMode::kOff) {
    const RangeInfo &r = kRanges[(int)c.range % kNumRanges];
    // 0 = low (Offset), 1 = high (Offset + Level); a form gives the values between.
    float x = 0;
    const bool muted = c.mute != st_[n].mod_mute;
    if (!muted) {
      if (st_[n].sig && Waving(n)) {
        const double p = phase >= 0 ? (double)phase : WavePhase(n, vt_);
        x = (float)WaveValue(c, p, st_[n].sh, st_[n].sh_prev, st_[n].sh_pp, st_[n].sh_next);
      } else if (st_[n].sig) {
        x = 1.0f;
      }
      if (c.invert) x = 1.0f - x;
    }
    const float pct = c.offset + c.level * x;
    v = (int)floorf(r.min_mv + (r.max_mv - r.min_mv) * pct * 0.01f + 0.5f);
    if (v > r.max_mv) v = r.max_mv;
    if (v < r.min_mv) v = r.min_mv;
    if (c.qmask) v = Quantise(n, v, r.min_mv, r.max_mv);
  }
  if (v != mv_[n]) {
    mv_[n] = (int16_t)v;
    dirty_ = true;
  }
}

// Quantiser: the nearest note of the scale at 1 V per octave, 0 V = C. A note played
// stays until the voltage is clearly nearer another one (8 mV), so a voltage on the
// boundary does not flicker; the result stays inside the output range.
int Engine::Quantise(int n, int mv, int lo_mv, int hi_mv) {
  const uint16_t mask = cfg_[n].qmask & 0x0FFF;
  if (!mask) return mv;
  constexpr float kSemi = 1000.0f / 12.0f;
  auto allowed = [&](int note) { return (mask >> (((note % 12) + 12) % 12)) & 1u; };
  auto volts = [&](int note) { return (float)note * kSemi; };
  const int n0 = (int)floorf((float)mv / kSemi + 0.5f);
  int best = INT16_MIN;
  for (int d = 0; d <= 6 && best == INT16_MIN; ++d) {
    const bool up = allowed(n0 + d), down = d && allowed(n0 - d);
    if (up && down) best = fabsf(volts(n0 + d) - mv) <= fabsf(volts(n0 - d) - mv) ? n0 + d : n0 - d;
    else if (up) best = n0 + d;
    else if (down) best = n0 - d;
  }
  if (best == INT16_MIN) return mv;
  // inside the range: the next allowed note inwards
  while (volts(best) > hi_mv + 0.5f) { --best; while (!allowed(best)) --best; }
  while (volts(best) < lo_mv - 0.5f) { ++best; while (!allowed(best)) ++best; }
  int16_t &q = st_[n].q_note;
  if (q != INT16_MIN && q != best && allowed(q) && volts(q) <= hi_mv + 0.5f && volts(q) >= lo_mv - 0.5f &&
      fabsf(volts(q) - mv) <= fabsf(volts(best) - mv) + 8.0f)
    best = q;
  q = (int16_t)best;
  return (int)floorf(volts(best) + 0.5f);
}

void Engine::Pulse(int n, Cycles t, Cycles hold) {
  vt_ = t;
  NewRandom(n);
  st_[n].rise_t = t;
  st_[n].sig = true;
  st_[n].fall_t = t + hold;
  st_[n].hold_pending = false;
  UpdateVoltage(n, 0.0f);
}

bool Engine::Chance(int pct) {
  if (pct >= 100) return true;
  if (pct <= 0) return false;
  rng_ ^= rng_ << 13;
  rng_ ^= rng_ >> 17;
  rng_ ^= rng_ << 5;
  return (int)(rng_ % 100u) < pct;
}

// Ghosts: 'ghosts' different free steps of the base pattern, new for every pass.
void Engine::RollGhosts(int n, int64_t pass) {
  State &s = st_[n];
  const OutputConfig &c = cfg_[n];
  s.ghost_pass = pass;
  s.ghost_mask = 0;
  int free_steps[kMaxEuclidSteps], nf = 0;
  for (int b = 0; b < c.steps && b < kMaxEuclidSteps; ++b)
    if (!(EuclidMask(c.steps, c.hits) >> b & 1u)) free_steps[nf++] = b;
  for (int g = 0; g < c.ghosts && nf > 0; ++g) {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    const int j = (int)(rng_ % (uint32_t)nf);
    s.ghost_mask |= 1u << free_steps[j];
    free_steps[j] = free_steps[--nf];
  }
}

// Does step k (counted from the start) sound? The pattern and the random draw are decided
// once per step, so planning the same step again (new tempo, external pulse) gives the same
// answer; the draw is compared with the Probability of the moment, so a Probability
// modulated before the step begins (Hold Step takes it 15 ms early) counts for that step
// without a new draw.
bool Engine::RollDecides(int n) {
  State &s = st_[n];
  if (s.fill) return true;
  if (!s.roll_base) return false;
  const int p = cfg_[n].probability;
  if (p >= 100) return true;
  if (p <= 0) return false;
  if (s.roll_u < 0) {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    s.roll_u = (int16_t)(rng_ % 100u);
  }
  return s.roll_u < p;
}

bool Engine::StepFires(int n, int64_t k) {
  State &s = st_[n];
  const OutputConfig &c = cfg_[n];
  if (k == s.roll_k) return RollDecides(n);
  s.roll_u = -1;
  if (s.fill) {
    s.roll_k = k;
    s.roll_base = true;
    return true;
  }
  bool fire = true;
  k = PatK(n, k);
  if (k < 0) k = 0;
  if (PatternMode(c.mode)) {
    const int len = EuclidLength(c);
    const int i = len <= 0 ? 0 : k >= 0 && k < 0x7FFFFFFF ? (int)((uint32_t)k % (uint32_t)len) : (int)(k % len);
    fire = len > 0 && EuclidHit(c, i);
    const int b = len > 0 ? EuclidBase(c, i) : -1;
    if (!fire && c.ghosts && b >= 0 && c.mode == OutputMode::kEuclid) {
      const int64_t pass = k / len;
      if (pass != s.ghost_pass) RollGhosts(n, pass);
      fire = (s.ghost_mask >> b) & 1u;
    }
  }
  s.roll_k = k + s.k_off;
  s.roll_base = fire;
  return RollDecides(n);
}

void Engine::Plan(int n, Cycles t) {
  State &s = st_[n];
  const OutputConfig &c = cfg_[n];
  s.next_t = kNever;
  s.up_t = kNever;
  s.replan = false;
  s.at_pulse = false;
  clock_.TakeInterval();  // a new pulse interval counts from here on
  if (s.hold_pending) {    // the pulse that rose last: when does it end?
    s.hold_pending = false;
    const Cycles hold = ClockHold(n);
    s.fall_t = hold == kNever ? kNever : s.rise_t + hold;
    if (s.fall_t < t) s.fall_t = t;
  }
  switch (c.mode) {
    case OutputMode::kClock:
    case OutputMode::kEuclid:
    case OutputMode::kStep:
    case OutputMode::kBarTrigger: {
      if (clock_.transport() != Transport::kPlaying) {
        // Stopped or paused: no new steps; a pulse that is high ends normally.
        if (s.sig && s.fall_t != kNever) {
          s.next_t = s.fall_t;
          s.next_rise = false;
        }
        return;
      }
      if (s.epoch != clock_.epoch()) {  // new start or reset: begin again at step 0
        s.epoch = clock_.epoch();
        s.last_k = -1;
        s.inclusive = true;
        s.roll_k = -1;
        s.ghost_pass = -1;
        s.k_off = 0;
        s.rat_n = 1;
        s.rat_j = 0;
        HumaniseReset(n);
      }
      const bool bar = c.mode == OutputMode::kBarTrigger;
      const Division &d = kDivisions[c.division % kNumDivisionSteps];
      const double r = bar ? 1.0 / BarBeats() : (double)d.steps / d.beats;  // steps per beat
      const double phi = bar ? 0.0 : c.phase / 100.0;
      int64_t k;
      int j = 0;
      if (s.last_k >= 0 && s.rat_j + 1 < s.rat_n) {
        k = s.last_k;
        j = s.rat_j + 1;
      } else if (s.last_k >= 0) {
        k = s.last_k + 1;
      } else {
        const double x = clock_.PosAt(t, OutSwing(c)) * r - phi;
        k = s.inclusive ? (int64_t)ceil(x - 1e-9) : (int64_t)floor(x + 1e-9) + 1;
        if (k < 0) k = 0;
      }
      if (s.pat_reset && j == 0) {
        s.pat_reset = false;
        s.k_off = k;
        s.roll_k = -1;
        s.ghost_pass = -1;
      }
      const double ev_pos = (k + phi + (j ? (double)j * PartsSpan(n) / s.rat_n : 0.0)) / r;
      Cycles rise = clock_.TimeOf(ev_pos, OutSwing(c));
      const Cycles hum = j ? s.hum_cur : HumaniseOffset(n, k, ev_pos);
      if (rise != kNever && hum != 0) {
        rise += hum;
        if (rise < t) rise = t;
      }
      if (s.phase_moved && j == 0 && rise != kNever && rise < t) rise = t;
      s.up_t = rise;
      s.up_step = j == 0;
      if (s.sig && s.fall_t != kNever) {
        // The pulse ends first, and always leaves a gap before the next step – also
        // before a step that waits for an external clock pulse: there the gap is kept
        // before the time the pulse is expected.
        Cycles f = s.fall_t;
        Cycles next = rise;
        if (next == kNever && clock_.ext_playing()) {
          next = clock_.ExpectedTimeOf(ev_pos, OutSwing(c));
          if (next != kNever && hum != 0) next += hum;
        }
        if (next != kNever && f > next - Us(kMinGapUs)) f = next - Us(kMinGapUs);
        if (f < t) f = t;
        s.fall_t = f;
        s.next_t = f;
        s.next_rise = false;
        return;
      }
      if (rise != kNever && s.fell_t != kNever && rise < s.fell_t + Us(kMinGapUs) && rise - s.fell_t >= 0)
        rise = s.fell_t + Us(kMinGapUs);
      const bool silent = j ? false : !StepFires(n, k);
      if (rise != kNever) {
        s.phase_moved = false;
        s.next_t = rise;
        s.next_rise = true;
        s.next_k = k;
        s.next_j = (uint8_t)j;
        s.next_silent = silent;
        if (!j) s.hum_next = hum;
      } else if (clock_.ext_playing() && fabs(clock_.Warp(ev_pos, OutSwing(c)) - clock_.next_pulse_pos()) < 1e-6) {
        // Waits for the next clock pulse and lands exactly on it: ExtPulse can
        // fire it at once, without planning first.
        s.at_pulse = true;
        s.pulse_p = ev_pos;
        s.pulse_k = k;
        s.pulse_j = (uint8_t)j;
        s.pulse_rise = true;
        s.pulse_silent = silent;
      }
      return;
    }
    case OutputMode::kTrigger:
      if (s.rat_j + 1 < s.rat_n) {
        const Cycles part = (Cycles)llround(TrigLen(n) * PartsSpan(n) * (s.rat_j + 1) / s.rat_n);
        const Cycles rise = s.rat_t0 + part;
        if (s.sig && s.fall_t != kNever && s.fall_t < rise) {
          s.next_t = s.fall_t;
          s.next_rise = false;
        } else {
          s.next_t = rise;
          s.next_rise = true;
          s.next_j = (uint8_t)(s.rat_j + 1);
          s.next_silent = false;
        }
        return;
      }
      if (s.sig && s.fall_t != kNever) {
        s.next_t = s.fall_t;
        s.next_rise = false;
      }
      return;
    case OutputMode::kStart:
    case OutputMode::kStop:
      if (s.sig && s.fall_t != kNever) {
        s.next_t = s.fall_t;
        s.next_rise = false;
      }
      return;
    case OutputMode::kGate: {
      const bool on = clock_.transport() != Transport::kStopped;
      if (s.sig != on) {
        s.sig = on;
        UpdateVoltage(n);
      }
      return;
    }
    case OutputMode::kOff:
      if (s.sig) {
        s.sig = false;
        UpdateVoltage(n);
      }
      return;
  }
}

void Engine::PlanAll(Cycles t) {
  for (int n = 0; n < kNumOutputs; ++n) Plan(n, t);
}

void Engine::Fire(int n) {
  ++fire_count_;
  State &s = st_[n];
  const Cycles t = s.next_t;
  const bool part = s.next_rise && s.next_j > 0;
  if (s.next_rise && !part) ++s.steps_begun;
  if (s.next_rise && !part && s.wave_pending) {
    s.wave_pending = false;
    CopyWave(cfg_[n], wave_pend_[n]);
  }
  if (s.next_rise && s.hold) {
    if (part) {
      s.rat_j = s.rat_n;
    } else {
      s.last_k = s.next_k;
      s.inclusive = false;
      s.rat_n = 1;
      s.rat_j = 0;
    }
    s.next_silent = false;
    s.next_j = 0;
    MarkReplan(n, t);
    return;
  }
  if (s.next_rise && !part && (cfg_[n].mode == OutputMode::kClock || PatternMode(cfg_[n].mode))) {
    const int len = EuclidLength(cfg_[n]);
    const int64_t pk = PatK(n, s.next_k);
    s.cur_step = len > 0 ? (int)(((pk % len) + len) % len) : -1;
  }
  if (s.next_rise) s.retrig = false;
  if (s.next_rise && s.next_silent) {  // a step that does not sound: count it, stay low
    s.next_silent = false;
    s.last_k = s.next_k;
    s.inclusive = false;
    s.rat_n = 1;
    s.rat_j = 0;
    if (s.sig) {
      s.sig = false;
      s.fall_t = kNever;
      s.hold_pending = false;
      UpdateVoltage(n);
    }
    MarkReplan(n, t);
    return;
  }
  vt_ = t;
  if (s.next_rise) {
    NewRandom(n);
    s.sig = true;
    if (part) {
      s.rat_j = s.next_j;
    } else if (cfg_[n].mode != OutputMode::kTrigger) {
      s.last_k = s.next_k;
      s.hum_cur = s.hum_next;
      BeginParts(n, StepCycles(n));
    }
    s.next_j = 0;
    s.inclusive = false;
    s.hold_pending = true;  // the fall is worked out after the DAC write (Plan)
    s.rise_t = t;
    s.fall_t = kNever;
    UpdateVoltage(n, 0.0f);
  } else {
    s.sig = false;
    s.fall_t = kNever;
    s.fell_t = t;
    UpdateVoltage(n);
  }
  MarkReplan(n, t);
}

bool Engine::AnyReplan() const {
  for (int n = 0; n < kNumOutputs; ++n) if (st_[n].replan) return true;
  return false;
}

void Engine::PlanPending() {
  for (int n = 0; n < kNumOutputs; ++n)
    if (st_[n].replan) Plan(n, st_[n].replan_t);
}

bool Engine::PlanOne() {
  Cycles key;
  const int best = ReplanCandidate(&key);
  if (best < 0) return false;
  Plan(best, st_[best].replan_t);
  return AnyReplan();
}

int Engine::ReplanCandidate(Cycles *key) const {
  int best = -1;
  Cycles bk = kNever;
  for (int n = 0; n < kNumOutputs; ++n) {
    const State &s = st_[n];
    if (!s.replan) continue;
    Cycles k = s.old_next_t > s.replan_t ? s.old_next_t : kNever;
    const OutputMode m = cfg_[n].mode;
    if (k == kNever && (m == OutputMode::kBarTrigger || m == OutputMode::kStart || m == OutputMode::kStop))
      k = kNever - 1;
    if (best < 0 || k < bk) { best = n; bk = k; }
  }
  if (key) *key = bk;
  return best;
}

Cycles Engine::NextFiringTime() const {
  Cycles m = clock_.pending_reset_time();
  const Cycles to = clock_.ext_timeout_time();
  if (to < m) m = to;
  for (int n = 0; n < kNumOutputs; ++n)
    if (st_[n].next_t < m) m = st_[n].next_t;
  return m;
}

Cycles Engine::NextEventTime() const {
  Cycles m = NextEdgeTime();
  // R1: a form refresh never comes just before an edge; the edge refreshes them.
  bool waving = false;
  for (int n = 0; n < kNumOutputs; ++n) waving |= Refreshing(n);
  const Cycles wt = wave_next_ > last_now_ ? wave_next_ : last_now_;
  if (waving && wt < m && (m == kNever || wt + wave_guard_ < m)) m = wt;
  return m;
}

// The next edge or other planned event, without the refresh of the forms.
Cycles Engine::NextEdgeTime() const {
  Cycles m = clock_.pending_reset_time();
  const Cycles to = clock_.ext_timeout_time();
  if (to < m) m = to;
  for (int n = 0; n < kNumOutputs; ++n)
    if (st_[n].replan && st_[n].replan_t < m) m = st_[n].replan_t;  // still to be planned
  for (int n = 0; n < kNumOutputs; ++n)
    if (st_[n].next_t < m) m = st_[n].next_t;
  return m;
}

void Engine::Process(Cycles now, bool defer, bool refresh) {
  if (now > last_now_) last_now_ = now;
  bool handled = false;
  for (int guard = 0; guard < 256; ++guard) {
    const Cycles t_reset = clock_.pending_reset_time();
    const Cycles t_out = clock_.ext_timeout_time();
    int best = -1;
    Cycles bt = kNever;
    for (int n = 0; n < kNumOutputs; ++n) {
      if (st_[n].next_t < bt) {
        bt = st_[n].next_t;
        best = n;
      }
    }
    Cycles m = bt;
    if (t_reset < m) m = t_reset;
    if (t_out < m) m = t_out;
    if (m == kNever || m > now) {
      if (!handled && refresh) TickWaves(now);
      if (defer || !AnyReplan()) return;
      PlanPending();
      continue;
    }
    handled = true;
    if (t_reset == m) {
      clock_.ExecutePendingReset();
      PlanAll(m);
    } else if (t_out == m) {
      Stop(m);  // external clock lost (Auto)
    } else {
      Fire(best);
    }
  }
}

// One output's new settings (Configure, Modulate). Returns whether its next steps must
// be planned anew.
bool Engine::ConfigureOutput(int n, const OutputConfig &o, bool step_at_now, bool bar_changed, bool from_mod) {
  State &s = st_[n];
  const bool mode_changed = o.mode != cfg_[n].mode;
  const bool glide_changed = GlidingShape(o.shape) != GlidingShape(cfg_[n].shape);
  const bool rhythm_changed = mode_changed || o.division != cfg_[n].division ||
                              o.phase != cfg_[n].phase || o.swing != cfg_[n].swing ||
                              (bar_changed && o.mode == OutputMode::kBarTrigger);
  // Only Phase changed: the steps keep their numbers, so each step plays exactly once –
  // the next one is the one after the step played last, at its new time (at once, if
  // that time has passed).
  const bool phase_only = rhythm_changed && !mode_changed && o.division == cfg_[n].division &&
                          o.swing == cfg_[n].swing && !(bar_changed && o.mode == OutputMode::kBarTrigger) &&
                          s.last_k >= 0 && s.epoch == clock_.epoch();
  const bool pattern_changed = o.steps != cfg_[n].steps || o.hits != cfg_[n].hits ||
                               o.rests != cfg_[n].rests || o.ghosts != cfg_[n].ghosts ||
                               o.rotate != cfg_[n].rotate ||
                               (!from_mod && o.probability != cfg_[n].probability);
  // Probability by modulation: the step planned next is decided again with its own draw
  const bool chance_changed = from_mod && o.probability != cfg_[n].probability;
  cfg_[n] = o;
  // A Mute trigger's turn ends with its connection (a new preset, a deleted row): else the
  // output stays silent with nothing left to turn it back.
  if (s.mod_mute) {
    bool has_mute = false;
    for (const Route &r : o.mod)
      has_mute |= r.source != ModSource::kOff && r.kind == TargetKind::kTrigger &&
                  r.target == (uint8_t)TriggerAction::kMute;
    if (!has_mute) s.mod_mute = false;
  }
  if (mode_changed) {
    s.sig = false;
    s.fall_t = kNever;
    s.hold_pending = false;
    s.retrig = false;
    s.rat_n = 1;
    s.rat_j = 0;
  }
  if (glide_changed && !mode_changed && s.sig) {
    // Pulse <-> form while high: the end of this step is worked out anew from its
    // start (a pulse whose time is up ends at once; a form holds to the step's end).
    s.fall_t = kNever;
    s.hold_pending = true;
  }
  if (rhythm_changed || pattern_changed) {  // the next step is decided anew
    s.roll_k = -1;
    s.ghost_pass = -1;
  }
  if (phase_only) s.phase_moved = true;
  if (rhythm_changed && !phase_only) {  // carry on with the next step after now (or at now, at a bar start)
    s.last_k = -1;
    s.inclusive = step_at_now;
    s.epoch = clock_.epoch();
    s.k_off = 0;
    s.retrig = false;
    s.rat_n = 1;
    s.rat_j = 0;
  }
  UpdateVoltage(n);
  return mode_changed || glide_changed || rhythm_changed || pattern_changed || chance_changed;
}

void Engine::Configure(const ClockSettings &cs, const OutputConfig out[kNumOutputs], Cycles now,
                       bool step_at_now, bool deferred) {
  clock_.Configure(cs, now);
  const bool bar_changed = cs.beats_per_bar != cs_.beats_per_bar;
  cs_ = cs;
  for (int n = 0; n < kNumOutputs; ++n) {
    st_[n].wave_pending = false;
    ConfigureOutput(n, out[n], step_at_now, bar_changed, false);
    changed_t_[n] = now;
  }
  if (deferred) {
    vt_ = now;
    for (int n = 0; n < kNumOutputs; ++n) MarkReplan(n, now + replan_lead_);
  } else {
    PlanAll(now);
  }
  for (int n = 0; n < kNumOutputs; ++n) UpdateVoltage(n);
}

void Engine::CopyWave(OutputConfig &to, const OutputConfig &from) {
  to.width = from.width;
  to.level = from.level;
  to.offset = from.offset;
  to.range = from.range;
  to.shape = from.shape;
  to.invert = from.invert;
  to.smooth = from.smooth;
  to.scale = from.scale;
  to.root = from.root;
  to.qmask = from.qmask;
}

void Engine::Modulate(int n, const OutputConfig &o, Cycles now) {
  vt_ = now;
  changed_t_[n] = now;
  State &s = st_[n];
  // A step begins within 15 ms: the modulation was taken for it (Hold Step and Bar take their
  // value that early), so the values of the form change when it begins, not before; Track
  // values in these 15 ms wait with them. The rhythm counts at once, so that step follows it.
  OutputConfig now_cfg = o;
  if (StepSoon(n, now, kWaveAheadUs) && cfg_[n].mode != OutputMode::kTrigger) {
    wave_pend_[n] = o;
    s.wave_pending = true;
    CopyWave(now_cfg, cfg_[n]);
  } else {
    s.wave_pending = false;
  }
  if (ConfigureOutput(n, now_cfg, false, false, true)) MarkReplan(n, now + replan_lead_);
}

void Engine::ModAction(int n, TriggerAction a, Cycles t) {
  State &s = st_[n];
  const OutputMode m = cfg_[n].mode;
  const bool grid = m == OutputMode::kClock || PatternMode(m) || m == OutputMode::kBarTrigger;
  const bool playing = clock_.transport() == Transport::kPlaying;
  vt_ = t;
  changed_t_[n] = t;
  switch (a) {
    case TriggerAction::kReset:  // the next step is step 1 of the pattern
      s.pat_reset = true;
      s.roll_k = -1;
      if (grid && playing) MarkReplan(n, t);
      break;
    case TriggerAction::kMute:
      s.mod_mute = !s.mod_mute;
      UpdateVoltage(n);
      break;
    case TriggerAction::kRetrigger:  // a new step starts now, off the grid
      if (s.hold) break;
      if (m == OutputMode::kTrigger) {
        ++s.steps_begun;
        BeginParts(n, TrigLen(n));
        s.rat_t0 = t;
        Pulse(n, t, TriggerHold(n));
        MarkReplan(n, t);
      } else if (grid && playing) {
        s.rat_n = 1;
        s.rat_j = 0;
        NewRandom(n);
        s.sig = true;
        s.rise_t = t;
        s.fall_t = kNever;
        s.hold_pending = true;
        s.retrig = Waving(n);
        s.retrig_pos = clock_.PosAt(t, OutSwing(cfg_[n]));
        UpdateVoltage(n, 0.0f);
        MarkReplan(n, t);
      }
      break;
    case TriggerAction::kSample:  // a new random value for S&H and Smooth Random
      NewRandom(n);
      UpdateVoltage(n);
      break;
    default:
      break;
  }
}

void Engine::ModGates(int n, uint8_t gates, Cycles t) {
  State &s = st_[n];
  s.rat_gate = gates & kGateRatchet;
  const bool hold = gates & kGateHold, fill = gates & kGateFill;
  if (fill != s.fill) s.roll_k = -1;
  const bool changed = hold != s.hold || fill != s.fill;
  s.hold = hold;
  s.fill = fill;
  if (changed && clock_.transport() == Transport::kPlaying) MarkReplan(n, t);
}

void Engine::Start(Cycles now) {
  const bool from_stop = clock_.transport() == Transport::kStopped;
  if (clock_.transport() == Transport::kPlaying) return;
  clock_.Start(now);
  rng_ ^= (uint32_t)now | 1u;
  if (!rng_) rng_ = 0x9E3779B9u;
  zero_ = false;
  for (int n = 0; n < kNumOutputs; ++n) {
    if (from_stop && cfg_[n].mode == OutputMode::kStart)
      Pulse(n, now, Us(cfg_[n].pulse_ms * 1000u));
    UpdateVoltage(n);
  }
  PlanAll(now);
}

void Engine::Pause(Cycles now) {
  clock_.Pause(now);
  PlanAll(now);
}

void Engine::Stop(Cycles now) {
  if (clock_.transport() == Transport::kStopped) {  // second stop: everything to 0 V
    zero_ = true;
    for (int n = 0; n < kNumOutputs; ++n) UpdateVoltage(n);
    return;
  }
  clock_.Stop(now);
  for (int n = 0; n < kNumOutputs; ++n) {
    State &s = st_[n];
    s.mod_mute = false;
    switch (cfg_[n].mode) {
      case OutputMode::kStop:
        Pulse(n, now, Us(cfg_[n].pulse_ms * 1000u));
        break;
      case OutputMode::kStart:
        break;  // a start pulse that is still high ends normally
      default:  // back to the start; a triggered pulse ends
        s.sig = false;
        s.fall_t = kNever;
        s.hold_pending = false;
        s.last_k = -1;
        s.roll_k = -1;
        s.ghost_pass = -1;
        s.cur_step = -1;
        s.k_off = 0;
        s.pat_reset = false;
        s.retrig = false;
        s.rat_n = 1;
        s.rat_j = 0;
        break;
    }
    UpdateVoltage(n);
  }
  PlanAll(now);
}

void Engine::Reset(Cycles now) {
  clock_.RequestReset(now);
  PlanAll(now);
}

void Engine::ExtPulse(Cycles t) {
  const Transport before = clock_.transport();
  if (!clock_.ExtPulse(t)) return;
  if (before == Transport::kStopped && clock_.transport() == Transport::kPlaying) {
    // Auto start by the external clock: the same as pressing start.
    zero_ = false;
    for (int n = 0; n < kNumOutputs; ++n)
      if (cfg_[n].mode == OutputMode::kStart) Pulse(n, t, Us(cfg_[n].pulse_ms * 1000u));
  }
  if (before != Transport::kPlaying) {
    PlanAll(t);
    for (int n = 0; n < kNumOutputs; ++n) UpdateVoltage(n);
    return;
  }
  // Running: the outputs that wait for exactly this pulse fire now; all others
  // are planned again with the new tempo after the DAC write (PlanPending).
  for (int n = 0; n < kNumOutputs; ++n) {
    State &s = st_[n];
    if (s.at_pulse && s.epoch == clock_.epoch() &&
        fabs(clock_.Warp(s.pulse_p, OutSwing(cfg_[n])) - clock_.pulse_pos()) < 1e-6) {
      s.at_pulse = false;
      s.next_t = t;
      s.next_rise = s.pulse_rise;
      s.next_k = s.pulse_k;
      s.next_j = s.pulse_j;
      s.next_silent = s.pulse_silent;
    } else {
      MarkReplan(n, t);
    }
  }
}

void Engine::Trigger(int source, Cycles t) {
  for (int n = 0; n < kNumOutputs; ++n) {
    if (cfg_[n].mode != OutputMode::kTrigger || cfg_[n].trig_source != source) continue;
    if (st_[n].hold) continue;
    ++st_[n].steps_begun;
    if (!st_[n].fill && !Chance(cfg_[n].probability)) continue;
    BeginParts(n, TrigLen(n));
    st_[n].rat_t0 = t;
    Pulse(n, t, TriggerHold(n));
    MarkReplan(n, t);  // the fall is planned after the DAC write
  }
}

}  // namespace tt
