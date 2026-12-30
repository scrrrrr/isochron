// isochron – calibration (power-on with the right encoder held)
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "app/isochron/calibrate.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>
#include "hal/adc.h"
#include "hal/calibration.h"
#include "hal/cv_cal.h"
#include "hal/dac8565.h"
#include "ui/layout.h"

namespace tt {

namespace {
constexpr uint32_t kSettleMs = 400;   // after each voltage of the CV scaling
constexpr uint32_t kAverageMs = 500;  // then averaged for this long
constexpr float kZeroOkMv = 20.0f;    // CV at 0 V results: "OK" below this distance from 0
constexpr float kZeroBadMv = 100.0f;  // … "!" above this one, "?" in between
constexpr uint32_t kTurnShowMs = 200;  // an arrow stays filled this long after the last turn step
constexpr int kBigY = 37;            // big value: centred between line 2 (ends at y 29) and the bottom line (y 55)
constexpr uint32_t kShowMs = 250;     // CV at 0 V: the reading shown is renewed this often
constexpr float kSteadyMv = 8.0f;      // CV at 0 V: steady when the reading moves less than 8 mV …
constexpr uint32_t kSteadyMs = 1000;   // … for one second
constexpr uint32_t kGiveUpMs = 5000;   // not steady after this long: it may be taken anyway
constexpr int kScalePoints = 8;       // −2 V … +5 V
const char kOut[] = "ABCD";
// The three points measured per output: volts and their place in the table (−3 V = 0).
constexpr int kDacVolts[3] = {-3, 1, 6};
constexpr int kDacIndex[3] = {0, 4, 9};

int Clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
}  // namespace

void CalibrationScreens::Begin(bool encoders_reversed) {
  reversed_ = encoders_reversed;
  done_ = false;
  finish_ms_ = 0;
  save_yes_ = false;
  for (int i = 0; i < 4; ++i) {
    scales_[i] = Calibration::cv_scale(i);
    scale_state_[i] = 0;
    poor_zero_[i] = poor_scale_[i] = false;
    adc_avg_[i] = shown_avg_[i] = (float)Adc::raw(i);
  }
  Go(0);
}

bool CalibrationScreens::Poor() const {
  for (int i = 0; i < 4; ++i)
    if (poor_zero_[i] || poor_scale_[i] || scale_state_[i] == 3) return true;
  return false;
}

void CalibrationScreens::Go(int step) {
  step_ = Clampi(step, 0, kNumSteps - 1);
  zero_phase_ = 0;
  take_anyway_ = false;
  for (int i = 0; i < 4; ++i)
    if (scale_state_[i] == 1) scale_state_[i] = 0;
  confirm_ = false;
  turn_ms_ = 0;
  SetOutputs();
}

// What the outputs put out: the voltage of the DAC step on its output, output A the
// voltage of the CV scaling, everything else 0 V.
void CalibrationScreens::SetOutputs() {
  for (int ch = 0; ch < 4; ++ch) Dac8565::Set(ch, Calibration::MillivoltsToDac(ch, 0));
  if (step_ >= kFirstDac && step_ < kFirstAdc) {
    int ch, pt;
    DacStep(step_, ch, pt);
    if (pt >= 0) Dac8565::Set(ch, Calibration::edit().dac_octaves[ch][kDacIndex[pt]]);
  } else if (step_ >= kFirstScale && step_ < kSave && scale_state_[step_ - kFirstScale] == 1) {
    Dac8565::Set(0, Calibration::MillivoltsToDac(0, (-2 + scale_point_) * 1000));
  }
}

// Straight lines between the measured points; above +6 V the line goes on (clamped).
void CalibrationScreens::FillDacTable(int ch) {
  uint16_t *t = Calibration::edit().dac_octaves[ch];
  for (int seg = 0; seg < 2; ++seg) {
    const int i0 = kDacIndex[seg], i1 = kDacIndex[seg + 1];
    for (int i = i0 + 1; i < i1; ++i)
      t[i] = (uint16_t)Clampi((int)lroundf(t[i0] + (float)(t[i1] - t[i0]) * (i - i0) / (i1 - i0)), 0, 65535);
  }
  const float per_volt = (float)(t[9] - t[4]) / 5.0f;
  for (int i = 10; i <= kCalOctaves; ++i) t[i] = (uint16_t)Clampi((int)lroundf(t[9] + per_volt * (i - 9)), 0, 65535);
}

void CalibrationScreens::StartScale(uint32_t now_ms) {
  const int in = step_ - kFirstScale;
  scale_state_[in] = 1;
  scale_point_ = 0;
  scale_t0_ = now_ms;
  scale_sum_ = 0;
  scale_n_ = 0;
  SetOutputs();
}

bool CalibrationScreens::Handle(const Event &ev, uint32_t now_ms) {
  if (done_) return done_;
  int d = ev.delta;
  if (reversed_) d = -d;
  if (finish_ms_) {
    if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) done_ = true;
    return done_;
  }
  if (confirm_) {
    if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
      confirm_ = false;
      save_yes_ = false;
      Calibration::Load();
      saved_ok_ = false;
      finish_ms_ = now_ms | 1u;
    } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
      confirm_ = false;
    }
    return done_;
  }
  if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncL) {
    Go(step_ + (d > 0 ? 1 : -1));
  } else if (ev.type == EvType::kLongPress && ev.ctl == Ctl::kEncL) {
    Go(kSave);
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL && step_ == kIntro) {
    done_ = true;
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL && step_ == kSave) {
    confirm_ = true;
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
    Go(step_ - 1);
  } else if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
    const int a = d < 0 ? -d : d, sgn = d < 0 ? -1 : 1;
    turn_dir_ = ev.delta < 0 ? -1 : 1;
    turn_ms_ = now_ms | 1u;
    if (step_ == kIntro) {
    } else if (step_ == kConnect) {
    } else if (step_ < kFirstAdc) {
      int ch, pt;
      DacStep(step_, ch, pt);
      if (pt < 0) return done_;
      uint16_t &c = Calibration::edit().dac_octaves[ch][kDacIndex[pt]];
      c = (uint16_t)Clampi(c + sgn * (a >= 3 ? 128 : a == 2 ? 16 : 1), 0, 65535);
      FillDacTable(ch);
      SetOutputs();
    } else if (step_ < kFirstScale) {
    } else if (step_ < kSave) {
      if (scale_state_[step_ - kFirstScale] == 3 && fail_usable_[step_ - kFirstScale]) take_anyway_ = sgn > 0;
    }
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
    if (step_ < kFirstAdc) {
      Go(step_ + 1);
    } else if (step_ < kFirstScale) {
      if (zero_phase_ == 0) {
        zero_phase_ = 1;
        zero_in_ = 0;
        zero_t0_ = zero_enter_ms_ = now_ms;
        zero_lo_ = zero_hi_ = shown_avg_[0];
      } else if (zero_phase_ == 2) {
        Go(step_ + 1);
      }
    } else if (step_ < kSave) {
      const int in = step_ - kFirstScale;
      if (scale_state_[in] == 2) {
        Go(step_ + 1);    // measured: on
      } else if (scale_state_[in] == 3 && fail_usable_[in] && take_anyway_) {
        scales_[in] = fail_scale_[in];
        Calibration::SetCvScales(scales_);
        scale_state_[in] = 2;
        poor_scale_[in] = true;
        Go(step_ + 1);
      } else if (scale_state_[in] != 1) {
        take_anyway_ = false;
        StartScale(now_ms);
      }
    } else {
      save_yes_ = true;
      saved_ok_ = Calibration::SaveAll();
      finish_ms_ = now_ms | 1u;
    }
  }
  return done_;
}

void CalibrationScreens::Poll(uint32_t now_ms) {
  if (finish_ms_) return;
  for (int i = 0; i < 4; ++i) adc_avg_[i] += ((float)Adc::raw(i) - adc_avg_[i]) * 0.02f;
  if (now_ms - shown_ms_ >= kShowMs) {
    shown_ms_ = now_ms;
    for (int i = 0; i < 4; ++i) shown_avg_[i] = adc_avg_[i];
    // CV at 0 V: steady when the readings stay within kSteadyMv for kSteadyMs; then it is
    // taken as 0 V and the next input follows. Not steady after kGiveUpMs: taken anyway,
    // marked "?".
    if (step_ >= kFirstAdc && step_ < kFirstScale && zero_phase_ == 1) {
      const int in = zero_in_;
      const float v = shown_avg_[in];
      if (v < zero_lo_) zero_lo_ = v;
      if (v > zero_hi_) zero_hi_ = v;
      const float mv_per_count = fabsf(Calibration::AdcToVolts(in, 1000));
      bool steady = false;
      if ((zero_hi_ - zero_lo_) * mv_per_count >= kSteadyMv) {
        zero_lo_ = zero_hi_ = v;
        zero_t0_ = now_ms;
      } else if (now_ms - zero_t0_ >= kSteadyMs) {
        steady = true;
      }
      const bool give_up = !steady && now_ms - zero_enter_ms_ >= kGiveUpMs;
      if (steady || give_up) {
        const int32_t old = Calibration::data().adc_offset[in];
        zero_val_[in] = Calibration::AdcToVolts(in, old - (int32_t)lroundf(adc_avg_[in]));
        Calibration::edit().adc_offset[in] = (uint16_t)Clampi((int)lroundf(adc_avg_[in]), 0, 4095);
        poor_zero_[in] = give_up;
        if (++zero_in_ >= 4) {
          zero_phase_ = 2;
        } else {
          zero_t0_ = zero_enter_ms_ = now_ms;
          zero_lo_ = zero_hi_ = shown_avg_[zero_in_];
        }
      }
    }
  }
  if (step_ < kFirstScale || step_ >= kSave) return;
  const int in = step_ - kFirstScale;
  if (scale_state_[in] != 1) return;
  const uint32_t t = now_ms - scale_t0_;
  if (t < kSettleMs) return;
  if (t < kSettleMs + kAverageMs) {
    scale_sum_ += Adc::raw(in);
    ++scale_n_;
    return;
  }
  scale_raw_[scale_point_] = scale_n_ ? (float)(scale_sum_ / scale_n_) : 0.0f;
  if (++scale_point_ < kScalePoints) {
    scale_t0_ = now_ms;
    scale_sum_ = 0;
    scale_n_ = 0;
    SetOutputs();
    return;
  }
  CvCalPoint pts[kScalePoints];
  for (int i = 0; i < kScalePoints; ++i) pts[i] = {(float)(-2 + i), scale_raw_[i]};
  const CvCalResult r = FitCvScale(pts, kScalePoints);
  worst_mv_[in] = r.worst_mv;
  problem_[in] = r.problem;
  fail_usable_[in] = !r.ok && r.usable;
  fail_scale_[in] = r.scale;
  take_anyway_ = false;
  scale_state_[in] = r.ok ? 2 : 3;
  if (r.ok) poor_scale_[in] = false;
  if (r.ok) {
    scales_[in] = r.scale;
    Calibration::SetCvScales(scales_);
  }
  SetOutputs();
}

namespace {
// Breaks 'text' into two lines at the last space that lets the first line fit 122 px.
void Wrap(const char *text, char *a, size_t na, char *b, size_t nb) {
  snprintf(a, na, "%s", text);
  b[0] = 0;
  if (Gfx::TextWidth(a) <= 122) return;
  for (int i = (int)strlen(a) - 1; i > 0; --i) {
    if (a[i] != ' ') continue;
    a[i] = 0;
    if (Gfx::TextWidth(a) <= 122) {
      snprintf(b, nb, "%s", text + i + 1);
      return;
    }
  }
}
// A button: the text centred on cx, in a frame with rounded corners (one pixel cut off at
// each corner), 5 px space left and right. Output screens: an arrow 14 px long, 13 px high,
// tip at x, pointing left (dir −1) or right (+1); hollow, or filled while the right encoder
// turns that way. The head edges run at 45°, one pixel per column, so they have no steps.
void Arrow(Gfx &g, int x, int cy, int dir, bool filled) {
  constexpr int kHalf = 6, kHead = kHalf + 1, kLen = 14, kShaft = 2;
  for (int i = 0; i < kLen; ++i) {
    const int px = x - dir * i;
    const int h = i < kHead ? i : kShaft;
    if (filled) {
      g.VLine(px, cy - h, 2 * h + 1);
    } else if (i == kHead - 1) {
      g.VLine(px, cy - h, h - kShaft + 1);
      g.VLine(px, cy + kShaft, h - kShaft + 1);
    } else if (i == kLen - 1) {
      g.VLine(px, cy - h, 2 * h + 1);
    } else {
      g.Pixel(px, cy - h);
      g.Pixel(px, cy + h);
    }
  }
}

void Button(Gfx &g, int cx, int y, const char *text) {
  const int w = Gfx::TextWidth(text) + 12, x = cx - w / 2;
  g.RoundFrame(x, y - 2, w, 12);
  g.Text(x + 6, y, text);
}
}  // namespace

void CalibrationScreens::Draw(Gfx &g, uint32_t now_ms) const {
  char buf[64], big[16];
  g.Fill(0, 0, 128, layout::kHeaderH);
  g.Text(3, layout::kHeaderTextY, "Calibration", true);
  // Top right the part, not the step: 1 outputs, 2 CV zero, 3 CV scaling;
  // nothing on the first screen and at Save.
  const int part = step_ == kIntro || step_ == kSave ? 0 : step_ < kFirstAdc ? 1 : step_ < kFirstScale ? 2 : 3;
  if (part) {
    snprintf(buf, sizeof buf, "%d/3", part);
    g.TextRight(125, layout::kHeaderTextY, buf, true);
  }
  if (finish_ms_) {
    static char a[64], b[64], c[64], rest[64];
    const char *t = saved_ok_   ? "Done! Your isochron is freshly calibrated and ready to go."
                    : save_yes_ ? "Save failed. Try again. There may be a hardware issue."
                                : "Calibration discarded.";
    Wrap(t, a, sizeof a, rest, sizeof rest);
    Wrap(rest, b, sizeof b, c, sizeof c);
    g.TextCentre(0, 127, 12, a);
    g.TextCentre(0, 127, 22, b);
    g.TextCentre(0, 127, 32, c);
    g.TextRight(125, 55, "\u2193 Restart");
    return;
  }
  // A left press goes back one screen: "↓ Back" bottom left, below the left encoder ; not
  // on the first screen and not in the box "Discard it anyway?".
  if (step_ != kIntro && step_ != kSave && !confirm_) g.Text(3, 55, "\u2193 Back");
  const char *l1 = "", *l2 = "";
  const char *act = nullptr;
  big[0] = 0;
  if (step_ == kIntro) {  // what is needed: centred on lines 2 and 3; left Exit, right Start
    g.TextCentre(0, 127, 22, "You need a multimeter");
    g.TextCentre(0, 127, 32, "and a short patch cable.");
    g.Text(3, 55, "\u2193 Exit");
    g.TextRight(125, 55, "\u2193 Start");
    return;
  }
  // Bottom right: "↓ Done" where a task is to be carried out (connect, turn, unplug,
  // patch), "↓ Next" on screens that only inform.
  if (step_ == kConnect) {
    static char a[48], b[48], c[48];
    snprintf(a, sizeof a, "%s", "Patch OUT A to a multi-");
    Wrap("meter (DC volts, 1 mV resolution).", b, sizeof b, c, sizeof c);
    g.TextCentre(0, 127, 12, a);
    g.TextCentre(0, 127, 22, b);
    g.TextCentre(0, 127, 32, c);
    g.TextRight(125, 55, "\u2193 Done");
    return;
  }
  if (step_ < kFirstAdc) {
    int ch, pt;
    DacStep(step_, ch, pt);
    if (pt < 0) {
      g.TextCentre(0, 127, 22, "Now move the patch cable");
      snprintf(buf, sizeof buf, "from OUT %c to OUT %c.", kOut[ch - 1], kOut[ch]);
      g.TextCentre(0, 127, 32, buf);
      g.TextRight(125, 55, "\u2193 Done");
      return;
    }
    static char text[64], l2buf[64], rest[64], l3buf[64];
    snprintf(text, sizeof text, "OUT %c: turn R encoder until meter reads %+d.000V.", kOut[ch],
             kDacVolts[pt]);
    Wrap(text, buf, sizeof buf, rest, sizeof rest);
    Wrap(rest, l2buf, sizeof l2buf, l3buf, sizeof l3buf);
    g.TextCentre(0, 127, 12, buf);
    g.TextCentre(0, 127, 21, l2buf);
    g.TextCentre(0, 127, 30, l3buf);
    // Two arrows for the right encoder. At the end of the range ("!" at the tip of the arrow
    // whose way is used up) the output cannot go further: a hint of a fault in the hardware.
    const bool turning = turn_ms_ && now_ms - turn_ms_ < kTurnShowMs;
    Arrow(g, 44, 45, -1, turning && turn_dir_ < 0);
    Arrow(g, 84, 45, 1, turning && turn_dir_ > 0);
    const uint16_t code = Calibration::data().dac_octaves[ch][kDacIndex[pt]];
    if (code == 0) g.Text(39, 42, "!");
    if (code == 65535) g.Text(88, 42, "!");
    g.TextRight(125, 55, "\u2193 Done");
    return;
  } else if (step_ < kFirstScale) {
    if (zero_phase_ == 0) {
      g.TextCentre(0, 127, 22, "Unplug all cables");
      g.TextCentre(0, 127, 32, "from CV1\u2013CV4.");
      g.TextRight(125, 55, "\u2193 Done");
      return;
    } else if (zero_phase_ == 1) {
      g.TextCentre(0, 127, 12, "Calibrating CV1 to CV4,");
      g.TextCentre(0, 127, 22, "waiting for steady values...");
      g.Frame(13, kBigY + 1, 102, 9);
      for (int i = 0; i <= zero_in_ && i < 4; ++i) g.Fill(15 + i * 25, kBigY + 3, 23, 5);
      return;
    } else {
      int cw = 0;
      for (const char *c : {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "+", "-"})
        if (Gfx::TextWidth(c) > cw) cw = Gfx::TextWidth(c);
      auto cell = [&](char ch) { return (ch == '.' ? cw / 2 : cw) + 1; };
      const int lw = Gfx::TextWidth("CV1: "), uw = Gfx::TextWidth(" V OK");
      int nw = 0;
      for (const char *p = "+0.000"; *p; ++p) nw += cell(*p);
      const int x0 = (128 - (lw + nw + uw)) / 2;
      for (int i = 0; i < 4; ++i) {
        const int y = 12 + i * 9;
        char lab[8], num[12];
        snprintf(lab, sizeof lab, "CV%d: ", i + 1);
        float v = zero_val_[i];
        if (v > 9.999f) v = 9.999f;
        if (v < -9.999f) v = -9.999f;
        snprintf(num, sizeof num, "%c%.3f", v < 0 ? '-' : '+', fabsf(v));
        g.Text(x0, y, lab);
        int x = x0 + lw;
        for (const char *p = num; *p; ++p) {
          const char one[2] = {*p, 0};
          g.Text(x + (cell(*p) - 1 - Gfx::TextWidth(one) + 1) / 2, y, one);
          x += cell(*p);
        }
        // Mark after each reading, by its distance from 0 alone: "OK" under 20 mV, "?" from 20
        // mV, "!" over 100 mV. An input that was not steady is not marked.
        const float mv = fabsf(zero_val_[i]) * 1000.0f;
        const char *mark = mv > kZeroBadMv ? " V !" : mv >= kZeroOkMv ? " V ?" : mv >= 10.0f ? " V OK" : " V Good!";
        g.Text(x0 + lw + nw, y, mark);
      }
      g.TextRight(125, 55, "\u2193 Next");
      return;
    }
  } else if (step_ < kSave) {
    const int in = step_ - kFirstScale;
    static char text[64], l2buf[64];
    const int st = scale_state_[in];
    if (st == 2)
      snprintf(text, sizeof text, "Calibrating CV%d... done!", in + 1);
    else if (st == 3)
      snprintf(text, sizeof text,
               fail_usable_[in] ? "%s at CV%d. Check cables."
                                : "%s at CV%d. Check cables and retest.",
               *problem_[in] ? problem_[in] : "Failed", in + 1);
    else if (st == 1)
      snprintf(text, sizeof text, "Calibrating CV%d...", in + 1);
    else
      snprintf(text, sizeof text, "Patch OUT A into CV%d.", in + 1);
    if (st == 0) {
      g.TextCentre(0, 127, 22, text);
      g.TextRight(125, 55, "\u2193 Done");
      return;
    }
    Wrap(text, buf, sizeof buf, l2buf, sizeof l2buf);
    l1 = buf;
    l2 = l2buf;
    switch (st) {
      case 1: {
        const uint32_t per = kSettleMs + kAverageMs, total = per * kScalePoints;
        uint32_t done = scale_point_ * per + (now_ms - scale_t0_);
        if (done > total) done = total;
        g.TextCentre(0, 127, 22, text);
        g.Frame(14, kBigY + 1, 100, 9);
        g.Fill(16, kBigY + 3, (int)(96u * done / total), 5);
        return;
      }
      case 2: {
        static char lin[40];
        snprintf(lin, sizeof lin, "Linearity: %s (%.1f mV)", worst_mv_[in] < 3.0f ? "Good!" : "OK", worst_mv_[in]);
        g.TextCentre(0, 127, 22, text);
        g.TextCentre(0, 127, 32, lin);
        g.Text(3, 55, "\u2193 Back");
        g.TextRight(125, 55, "\u2193 Next");
        return;
      }
      case 3: {
        static char rest[64], l3buf[64];
        snprintf(rest, sizeof rest, "%s", l2buf);
        Wrap(rest, l2buf, sizeof l2buf, l3buf, sizeof l3buf);
        g.TextCentre(0, 127, 12, l1);
        g.TextCentre(0, 127, 22, l2);
        g.TextCentre(0, 127, 32, l3buf);
        if (fail_usable_[in]) {
          Button(g, 64, 42, take_anyway_ ? "Accept" : "Retest");
          g.TextRight(125, 55, "Select & \u2193");
        } else {
          g.TextRight(125, 55, "\u2193 Retest");
        }
        return;
      }
      default:
        act = "Done";
        break;
    }
  } else {
    g.TextCentre(0, 127, 22, "Success! Save calibration?");
    if (confirm_) {
      g.Fill(0, 10, 128, 54, false);
      g.RoundFrame(2, 10, 124, 42);
      g.TextCentre(2, 125, 26, "Are you sure?");
      g.Text(3, 55, "\u2193 Cancel");
      g.TextRight(125, 55, "\u2193 Discard");
      return;
    }
    g.Text(3, 55, "\u2193 Discard");
    g.TextRight(125, 55, "\u2193 Save");
    return;
  }
  g.TextCentre(0, 127, 12, l1);
  g.TextCentre(0, 127, 22, l2);
  g.Text10((128 - Gfx::TextWidth10(big)) / 2, kBigY, big);
  if (act) {
    char a[24];
    snprintf(a, sizeof a, "\u2193 %s", act);
    g.TextRight(125, 55, a);
  }
}

}  // namespace tt
