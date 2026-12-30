// isochron – the main screen, the monitor, the clock check, the scale keyboard and the screen switch
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Part of ui.cpp: included at its end, in this order, and not compiled on its own.

// ------------------------------------------------------------------ main screen


void Ui::DrawTempo(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms) {
  // Thin-line digits: the clock is not running (stopped or paused, see the icon).
  const bool not_running = snap.transport != Transport::kPlaying;
  const bool stopped = snap.transport == Transport::kStopped;
  const bool no_clock = NoClockOutputs();
  if (screen_ == Screen::kTap) {
    // Tap tempo: "TAP" at the top, the tempo so far, and the count.
    g.Fill(kTransportIconX - 2, kTransportIconY - 1, Gfx::TextWidth("TAP") + 4, 9);
    g.Text(kTransportIconX, kTransportIconY, "TAP", true);
  } else {
    const font::Icon icon = snap.transport == Transport::kPlaying ? font::Icon::kPlay
                            : snap.transport == Transport::kPaused ? font::Icon::kPause
                                                                   : font::Icon::kStop;
    // 8 x 8: baseline and left edge as the 7 x 7 icons before, one pixel taller and wider.
    const int x = g.Icon(kTransportIconX, kTransportIconY - 1, icon);
    if (snap.ext) g.Text(x + 3, kTransportIconY, "EXT");
    // Each tap from a TR input: "TAP" right-aligned with the rightmost beat dot,
    // the counterpart of the transport icon on the left.
    if ((int32_t)(tap_flash_until_ - now_ms) > 0) {
      const int right = kBeatRowX0 + kBeatRowSpan, w = Gfx::TextWidth("TAP");
      g.Fill(right - w - 1, kTransportIconY - 1, w + 4, 9);
      g.Text(right - w + 1, kTransportIconY, "TAP", true);
    }
  }
  char buf[16];
  int bpm = snap.ext ? snap.bpm : s_->clock.bpm;
  const bool tempo_mod = !snap.ext && (glob_.active & ((1u << (int)GlobalParam::kBpm) | (1u << (int)GlobalParam::kMultiplier)));
  if (tempo_mod) bpm = glob_.Tempo();
  if (screen_ == Screen::kTap && ntaps_ >= 2) {
    const uint32_t span = taps_[ntaps_ - 1] - taps_[0];
    if (span) bpm = (int)((60000u * (ntaps_ - 1) + span / 2) / span);
  }
  // External clock: the tempo with its tenths, "120.4" – whole BPM in the huge digits,
  // the tenth at half their size after a point (SetExtTempo: steady value).
  int tenth = -1;
  if (snap.ext && snap.ext_tempo && screen_ != Screen::kTap && shown_bpm10_ > 0) {
    if (shown_tenths_) {
      bpm = shown_bpm10_ / 10;
      tenth = shown_bpm10_ % 10;
    } else {
      bpm = (shown_bpm10_ + 5) / 10;
    }
  }
  if (snap.ext && !snap.ext_tempo) snprintf(buf, sizeof(buf), "---");
  else snprintf(buf, sizeof(buf), "%d", bpm);
  const int w = Gfx::HugeWidth(buf);
  g.Huge((60 - w) / 2, kTempoDigitsY, buf,
         (not_running || no_clock) && screen_ != Screen::kTap);
  if (tenth >= 0) {
    const bool thin = (not_running || no_clock);
    const int px = (60 - w) / 2 + w + 2;
    if (thin) {
      g.Pixel(px, kTempoDigitsY + 21);
    } else {
      g.Fill(px, kTempoDigitsY + 22, 2, 2);
    }
    g.HugeHalf(px + 4, kTempoDigitsY + (thin ? 10 : 12), (char)('0' + tenth), thin);
  }
  if (tempo_mod && screen_ != Screen::kTap) {
    const int tx = (60 - w) / 2 - 6;
    g.Text(tx < 0 ? 0 : tx, kTempoDigitsY + 1, "~");
  }

  // Bottom line: info text, tap count, "no clock outs" or the beat dots.
  if (screen_ == Screen::kTap) {
    snprintf(buf, sizeof(buf), "Tap %d of 4", ntaps_);
    g.TextCentre(0, 60, 49, buf);
  } else if ((int32_t)(info_until_ - now_ms) > 0) {
    g.TextCentre(0, 60, 49, info_);
  } else if (no_clock) {
    g.TextCentre(0, 60, 49, "no clock outs");
  } else {
    const int beats = snap.beats_per_bar;
    const int beat = stopped ? -1 : ((int)floor(snap.pos + 1e-9)) % beats;
    if (beats > kMaxBeatDots) {
      if (stopped) snprintf(buf, sizeof(buf), "-/%d", beats);
      else snprintf(buf, sizeof(buf), "%d/%d", beat + 1, beats);
      g.TextCentre(0, 60, 49, buf);
    } else {
      for (int i = 0; i < beats; ++i) {
        const int x = BeatDotX(i, beats);
        if (i == beat) g.Disc(x, kBeatRowY, 3);
        else g.Pixel(x, kBeatRowY);
      }
    }
  }
}

void Ui::DrawMonitor(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms) {
  // Left: TR1–TR4 as squares at the top (as on the front panel), CV1–CV4 below
  // them as frames of the same width. Right: the outputs A–D the same way, each
  // titled by its shape from the main screen – a circle for an output on the
  // clock, a square for one on its own timing – filled while the output is high; a
  // second ruler at the right edge. All frames run from −3 V to +6 V and are
  // divided at 0 V: positive voltages fill the upper chamber, negative ones the
  // lower; 5 V is marked by a dot on each side.
  constexpr int kXs[4] = {19, 32, 45, 58};       // inputs: centres, frames 11 px wide
  constexpr int kOx[4] = {80, 93, 106, 119};     // outputs: the last frame ends at x 124
  constexpr int kSq = 11, kTrY = 1;
  constexpr int kTop = 14, kBot = 63;            // frame: 2 px below the titles, to the bottom edge
  constexpr int kIt = kTop + 2, kIb = kBot - 2;  // inner area: 1 px gap to the frame
  static_assert(kIb - kIt == 45, "exactly 5 px per volt, so the ruler ticks are even");
  constexpr int kLeft = 3, kRulerX = 11;
  auto vy = [](float v) {
    if (v < -3.0f) v = -3.0f;
    if (v > 6.0f) v = 6.0f;
    return (int)lroundf(kIb - (v + 3.0f) / 9.0f * (kIb - kIt));
  };
  const int y0 = vy(0.0f), y5 = vy(5.0f);
  auto ruler = [&](int x, int dir) {
    g.VLine(x, kIt, kIb - kIt + 1);
    for (int v = -3; v <= 6; ++v) {
      const int yy = vy((float)v);
      if (v == 0 || v == 5) g.HLine(dir < 0 ? x - 2 : x + 1, yy, 2);
      else g.Pixel(x + dir, yy);
    }
  };
  auto bar = [&](int x, float v) {
    g.Frame(x - 5, kTop, 11, kBot - kTop + 1);
    g.HLine(x - 5, y0, 11);
    const int y = vy(v);
    if (y < y0 - 1) g.Fill(x - 3, y, 7, y0 - 1 - y);
    else if (y > y0 + 1) g.Fill(x - 3, y0 + 2, 7, y - y0 - 1);
    g.Pixel(x - 4, y5);
    g.Pixel(x + 4, y5);
  };
  g.Icon(kLeft, kTrY + 3, font::Icon::kTrWave);
  ruler(kRulerX, -1);
  g.Text(kLeft, y5 - 3, "5");
  g.Text(kLeft, y0 - 3, "0");
  for (int i = 0; i < 4; ++i) {
    const int x = kXs[i];
    const char num[2] = {(char)('1' + i), 0};
    if (rt::TrigLit(i, now_ms)) g.Fill(x - kSq / 2, kTrY, kSq, kSq);
    else g.Frame(x - kSq / 2, kTrY, kSq, kSq);
    g.TextCentreXor(x - kSq / 2, x + kSq / 2, kTrY + 2, num);
    bar(x, Calibration::AdcToVolts(i, Adc::value(i)));
  }
  for (int n = 0; n < kNumOutputs; ++n) {
    const int x = kOx[n];
    if (snap.rises[n] != seen_rises_[n]) {  // short pulses stay visible for 50 ms
      seen_rises_[n] = snap.rises[n];
      lit_until_[n] = now_ms + kLitMs;
    }
    const bool lit = (snap.high[n] || (int32_t)(lit_until_[n] - now_ms) > 0) && !snap.zeroed;
    if (snap.high[n]) lit_mv_[n] = snap.mv[n];
    const float v = (lit && !snap.high[n] ? lit_mv_[n] : snap.mv[n]) / 1000.0f;
    // Titles: not animated – the bars show the activity – but drawn as on the main
    // screen: a solid frame in use, every second pixel when muted (variant A), the
    // letter alone when Off.
    const OutputGlyph glyph = GlyphFor(s_->out[n].mode, false);
    const bool mute = s_->out[n].mute;
    const char name[2] = {OutputChar(n), 0};
    if (glyph == OutputGlyph::kSquare) {
      if (mute) g.SquareEvery2(x, kTrY + kSq / 2, kSq / 2);
      else g.SquareFrame(x, kTrY + kSq / 2, kSq / 2, 1, false);
    } else if (glyph == OutputGlyph::kCircle) {
      if (mute) g.RingEvery2(x, kTrY + kSq / 2, kSq / 2);
      else g.Ring(x, kTrY + kSq / 2, kSq / 2);
    }
    g.TextCentre(x - kSq / 2, x + kSq / 2, kTrY + 2, name);
    if (glyph != OutputGlyph::kLetterOnly) g.VLine(x, kTrY + kSq, kTop - kTrY - kSq);
    bar(x, v);
  }
}


int Ui::ClockInput() const {
  for (int n = 0; n < kNumTrigIn; ++n)
    if (s_->tr_role[n] == InputRole::kClock) return n;
  return -1;
}

// Clock check. Left: the input and its PPQN, the tempo measured there – bold when
// it is isochron's tempo (Source Ext, playing), thin when it is only the clock
// arriving – with as many decimals as are certain, and the jitter. Right: each of
// the last 55 beats against a straight clock at their average tempo, newest at the right,
// and the largest offset in ms.
void Ui::DrawClockCheck(Gfx &g, const rt::Snapshot &snap) {
  const ClockWatch::View &v = watch_;
  const bool mon = function() == Function::kBpmMonitor;  // BPM Monitor: its own input and PPQN
  const int in = mon ? s_->setup.mon_input : ClockInput();
  const ClockSettings &c = s_->clock;
  char buf[24];
  constexpr int kDiv = 70;          // the dotted divider
  constexpr int kLeftW = kDiv - 1;  // room for the tempo
  constexpr int kJitterY = 57;
  const int ppqn = kExtPpqnValues[(mon ? s_->setup.mon_ppqn : c.ppqn_index) % kNumPpqnValues];
  const int ri = c.ratio_index % kNumExtRatios;
  if (!mon && c.source == ClockSource::kExt && ri != kDefaultExtRatio)
    snprintf(buf, sizeof(buf), "TR%d %d %s", in + 1, ppqn, kExtRatios[ri].label);
  else
    snprintf(buf, sizeof(buf), "TR%d %d PPQN", in + 1, ppqn);
  g.TextCentre(0, kDiv - 2, 0, buf);
  const bool thin = !mon && !(snap.ext && snap.transport == Transport::kPlaying);
  if (!v.valid) {
    const int w = Gfx::HugeWidth("---");
    g.Huge((kDiv - 2 - w) / 2, kTempoDigitsY, "---", true);
    g.TextCentre(0, kDiv - 2, kJitterY, "no pulses");
  } else {
    int dec = v.decimals < 0 ? 0 : v.decimals > 2 ? 2 : v.decimals;
    const int half = 9;
    long scale, fixed;
    int w, total;
    for (;;) {
      scale = dec == 2 ? 100 : dec == 1 ? 10 : 1;
      fixed = lround(v.bpm * scale);
      snprintf(buf, sizeof(buf), "%ld", fixed / scale);
      w = Gfx::HugeWidth(buf);
      total = w + (dec ? 4 + dec * half - 2 : 0);
      if (total <= kLeftW || dec == 0) break;
      --dec;
    }
    int x = (kLeftW - total) / 2;
    if (x < 0) x = 0;
    g.Huge(x, kTempoDigitsY, buf, thin);
    if (dec) {
      const int px = x + w + 1;
      if (thin) g.Pixel(px, kTempoDigitsY + 21);
      else g.Fill(px, kTempoDigitsY + 22, 2, 2);
      char frac[4];
      snprintf(frac, sizeof(frac), "%0*ld", dec, fixed % scale);
      for (int i = 0; i < dec; ++i)
        g.HugeHalf(px + 4 + i * half, kTempoDigitsY + (thin ? 10 : 12), frac[i], thin);
    }
    const double j = v.jitter_ms;
    if (!v.jitter_ok) snprintf(buf, sizeof(buf), "Jitter -");
    else if (j < 0.01) snprintf(buf, sizeof(buf), "Jitter <0.01ms");
    else if (j < 1) snprintf(buf, sizeof(buf), "Jitter %.2fms", j);
    else if (j < 10) snprintf(buf, sizeof(buf), "Jitter %.1fms", j);
    else snprintf(buf, sizeof(buf), "Jitter %dms", (int)lround(j));
    g.TextCentre(0, kDiv - 2, kJitterY, buf);
  }
  // Strip chart: the scale is the smallest step that holds every beat.
  constexpr int kX0 = kDiv + 3, kX1 = Gfx::kW - 1, kTop = 9, kH = 44;
  constexpr int kMid = kTop + kH / 2;
  g.VLine(kDiv, 0, Gfx::kH, true);
  for (int y = kMid - 2; y <= kMid + 2; ++y) g.Pixel(kDiv, y);
  g.Pixel(kDiv + 1, kMid);
  static const float kSteps[] = {0.1f, 0.2f, 0.5f, 1, 2, 5, 10, 20, 50};
  constexpr int kNumSteps = sizeof(kSteps) / sizeof(kSteps[0]);
  float peak = 0;
  for (int i = 0; i < v.n; ++i) peak = fabsf(v.dev[i]) > peak ? fabsf(v.dev[i]) : peak;
  int si = 0;
  while (si < kNumSteps - 1 && peak > kSteps[si] * 1.0001f) ++si;
  const float range = kSteps[si];
  auto label = [&](char sign, float r, char *out, size_t size) {
    if (r < 1) {
      char t[12];
      snprintf(t, sizeof(t), "%.2f", r);
      snprintf(out, size, "%c%s", sign, t + 1);
    } else {
      snprintf(out, size, "%c%d", sign, (int)r);
    }
  };
  char lo[12];
  label('+', range, buf, sizeof(buf));
  label('-', range, lo, sizeof(lo));
  strncat(buf, "/", sizeof(buf) - strlen(buf) - 1);
  strncat(buf, lo, sizeof(buf) - strlen(buf) - 1);
  g.TextCentre(kDiv + 2, kX1, 0, buf);
  for (int x = kX0; x <= kX1; x += 4) g.Pixel(x, kMid);
  // A step in the tempo: an upright line of 13 px on the middle where the new part begins.
  for (int j = 0; j < v.nseg; ++j) {
    const int x = kX1 - (v.n - 1 - v.seg[j]);
    if (x >= kX0) g.VLine(x, kMid - 6, 13);
  }
  for (int i = 0; i < v.n; ++i) {
    const int x = kX1 - (v.n - 1 - i);
    if (x < kX0) continue;
    int y = kMid + (int)lroundf(v.dev[i] / range * (kH / 2));
    if (y < kTop) y = kTop;
    if (y > kTop + kH - 1) y = kTop + kH - 1;
    g.Pixel(x, y);
  }
  if (v.valid && v.drift_ok) {
    const double d = v.drift_ms;
    if (d < 0.005) {
      snprintf(buf, sizeof(buf), "Drift <.01ms");
    } else if (d < 1) {
      char t[12];
      snprintf(t, sizeof(t), "%.2f", d);
      snprintf(buf, sizeof(buf), "Drift \xC2\xB1%sms", t + 1);
    } else if (d < 10) {
      snprintf(buf, sizeof(buf), "Drift \xC2\xB1%.1fms", d);
    } else {
      snprintf(buf, sizeof(buf), "Drift \xC2\xB1%dms", (int)lround(d));
    }
    g.TextCentre(kDiv + 2, kX1, 57, buf);
  } else {
    g.TextCentre(kDiv + 2, kX1, 57, "Drift -");
  }
}

void Ui::DrawOutputs(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms) {
  for (int n = 0; n < kNumOutputs; ++n) {
    OutputConfig o = s_->out[n];
    if (snap.mod_mute >> n & 1u) o.mute = !o.mute;
    const bool sel = n == sel_ && screen_ != Screen::kMonitor;  // no selection shown while monitoring
    const int cx = kCx[n], cy = kCy[n];
    if (snap.rises[n] != seen_rises_[n]) {  // short pulses stay visible for 50 ms
      seen_rises_[n] = snap.rises[n];
      lit_until_[n] = now_ms + kLitMs;
    }
    // Output "LEDs" Off: the shapes stay empty on the main screen; the monitor always shows activity.
    const bool fill = function() == Function::kMasterClock ? s_->setup.master_fill : s_->setup.output_fill;
    const bool animate = fill || screen_ == Screen::kMonitor;
    const bool lit = animate && (snap.high[n] || (int32_t)(lit_until_[n] - now_ms) > 0) && !snap.zeroed;
    float level = lit ? 1.0f : 0.0f;
    if (animate && TakesShape(o.mode) && GlidingShape(o.shape)) {
      // A form: the shape fills with the voltage, from the bottom of the range up.
      const RangeInfo &r = kRanges[(int)o.range % kNumRanges];
      level = (float)(snap.mv[n] - r.min_mv) / (float)(r.max_mv - r.min_mv);
      if (level < 0) level = 0;
      if (level > 1) level = 1;
    }
    const OutputGlyph glyph = GlyphFor(o.mode, false);
    if (glyph == OutputGlyph::kLetterOnly) {
      if (sel) g.ThickRingHalftone(cx, cy, kOutputRadius, kSelectFrameW);  // Off: half-tone, not solid
    } else if (glyph == OutputGlyph::kSquare) {
      g.SquareFrame(cx, cy, kSquareHalf, sel ? kSelectFrameW : 1, o.mute);
      if (!o.mute) g.LiquidSquare(cx, cy, kSquareHalf - 2, level);
    } else {
      if (sel) g.ThickRing(cx, cy, kOutputRadius, kSelectFrameW, o.mute);
      else if (o.mute) g.MuteDots(cx, cy, kOutputRadius);
      else g.Ring(cx, cy, kOutputRadius);
      if (!o.mute) g.LiquidDisc(cx, cy, kOutputRadius - 2, level);
    }
    const char name[2] = {OutputChar(n), 0};
    // Modulation: a small "~" below the letter, inside the shape; the letter moves up 2
    // px to make room. Both are drawn inverting what is underneath, so they read on an
    // empty and on a filled shape alike.
    const bool mod = RoutesInUse(s_->out[n]) && screen_ != Screen::kMonitor;
    g.TextCentreXor(cx - 5, cx + 5, mod ? cy - 5 : cy - 3, name);
    if (mod) {
      const int x = cx - 3, y = cy + 4;
      static constexpr int8_t kTilde[6][2] = {{1, 0}, {2, 0}, {5, 0}, {0, 1}, {3, 1}, {4, 1}};
      for (const auto &p : kTilde) g.Pixel(x + p[0], y + p[1], !g.Get(x + p[0], y + p[1]));
    }
  }
}

// System › Scales, the keyboard: one octave at the bottom of the screen, white keys
// light and black keys dark; a note of the scale has a small square of the other colour
// on its key, and a line above the keys shows the key chosen, as over the steps of Edit
// Steps. The title says the note and whether it is in.
void Ui::DrawScaleEdit(Gfx &g) {
  const int k = edit_id_ - kUser1;
  const uint16_t m = s_->setup.user_scale[k];
  char buf[16];
  g.Clear();
  g.Fill(0, 0, 128, kHeaderH);
  g.Icon(2, kHeaderTextY, font::Icon::kGear, true);
  snprintf(buf, sizeof(buf), "User %d", k + 1);
  g.Text(kTitleX, kHeaderTextY, buf, true);
  snprintf(buf, sizeof(buf), "%s %s", kNoteNames[scale_cur_], (m >> scale_cur_ & 1) ? "on" : "off");
  g.TextRight(125, kHeaderTextY, buf, true);
  static const uint8_t kWhite[7] = {0, 2, 4, 5, 7, 9, 11};
  static const uint8_t kBlack[5] = {1, 3, 6, 8, 10};
  static const uint8_t kBlackPos[5] = {0, 1, 3, 4, 5};
  constexpr int kKeyW = 11, kKeyH = 44, kTop = 19, kBlackW = 7, kBlackH = kKeyH * 6 / 10;
  constexpr int x0 = (Gfx::kW - 7 * kKeyW) / 2;
  int sx = 0, sw = 0;
  for (int i = 0; i < 7; ++i) {
    const int x = x0 + i * kKeyW, n = kWhite[i];
    g.Fill(x, kTop, kKeyW - 1, kKeyH);
    if (m >> n & 1) g.Fill(x + (kKeyW - 5) / 2, kTop + kKeyH - 7, 4, 4, false);
    if (n == scale_cur_) { sx = x; sw = kKeyW - 1; }
  }
  for (int i = 0; i < 5; ++i) {
    const int x = x0 + (kBlackPos[i] + 1) * kKeyW - (kBlackW + 1) / 2, n = kBlack[i];
    g.Fill(x, kTop, kBlackW, kBlackH, false);
    if (m >> n & 1) g.Fill(x + 2, kTop + kBlackH - 5, 3, 3);
    if (n == scale_cur_) { sx = x; sw = kBlackW; }
  }
  g.Fill(sx, kTop - 5, sw, 2);
}

// The screen, and over it the question of System › Function when it is open.
void Ui::Draw(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms) {
  if (function() == Function::kBpmMonitor && screen_ == Screen::kMain) DrawClockCheck(g, snap);
  else DrawScreen(g, snap, now_ms);
  if (fn_ask_ >= 0) DrawQuestion(g, "Do you want to", "switch now?", "The clock stops.", "Switch");
}

void Ui::DrawScreen(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms) {
  switch (screen_) {
    case Screen::kSystem:
    case Screen::kOutput:
    case Screen::kMod:
    case Screen::kIntMod:
    case Screen::kGlobMod:
      if (screen_ == Screen::kSystem && editing_ && edit_id_ >= kUser1 && edit_id_ <= kUser3) {
        DrawScaleEdit(g);
        return;
      }
      DrawList(g, snap);
      if (screen_ == Screen::kOutput) DrawAction(g);
      return;
    case Screen::kPresets:
      DrawPresets(g, now_ms);
      if (menu_n_) DrawPresetMenu(g);
      if (confirm_ != PresetAct::kNone) DrawConfirm(g);
      return;
    case Screen::kPresetName:
      DrawName(g);
      return;
    case Screen::kMonitor:
      if (monitor_page_ == 1 && ClockInput() >= 0) DrawClockCheck(g, snap);
      else DrawMonitor(g, snap, now_ms);
      return;
    default:
      DrawTempo(g, snap, now_ms);
      break;
  }
  DrawOutputs(g, snap, now_ms);
  if (screen_ == Screen::kMain && (int32_t)(banner_until_ - now_ms) > 0) {
    g.Fill(0, 48, Gfx::kW, 12);
    g.TextCentre(0, Gfx::kW - 1, 51, banner_, true);
  }
}

}  // namespace tt
