// isochron – the System and Output lists: their rows and values, editing, the modulation pages,
// the preview at the top of the Output list and the choice pop-ups
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Part of ui.cpp: included at its end, in this order, and not compiled on its own.

// ------------------------------------------------------------------ lists

int Ui::BuildRows(Row *rows) const {
  int n = 0;
  auto add = [&](uint8_t id, const char *label, bool section = false, bool info = false) {
    if (n < kMaxRows) rows[n++] = {id, section, info, label};
    else rows_full_ = true;
  };
  if (screen_ == Screen::kMod) {
    const OutputConfig &o = s_->out[sel_];
    if (mod_target_ < 0) {
      for (int a = 0; a < (int)TriggerAction::kCount; ++a) add((uint8_t)(kTrigAct0 + a), NameOf((TriggerAction)a));
    } else {
      add(kModSource, "Source");
      if (FindRoute(o, TargetKind::kParam, (uint8_t)mod_target_) >= 0) {
        add(kModAmount, "Amount");
        add(kModOffset, "Offset");
        add(kModHold, "Hold");
        add(kModSlew, "Slew");
      }
    }
    return n;
  }
  if (screen_ == Screen::kGlobMod) {
    add(kGSource, "Source");
    if (s_->global[glob_sel_].source != ModSource::kOff) {
      add(kGTarget, "Target");
      add(kGAmount, "Amount");
      add(kGOffset, "Offset");
      add(kGHold, "Hold");
      add(kGSlew, "Slew");
    }
    return n;
  }
  if (screen_ == Screen::kIntMod) {
    const IntModConfig &m = s_->intmod[int_sel_];
    add(kIntType, "Type");
    if (m.type == IntModType::kSteppedRandom || m.type == IntModType::kSmoothRandom)
      add(kIntSeed, "\u2937 Seed");
    add(kIntRate, "Rate");
    add(kIntPhase, "Phase");
    return n;
  }
  if (screen_ == Screen::kSystem) {
    const bool ext = s_->clock.source == ClockSource::kExt;
    const Function fn = function();
    // Function (Full, Master Clock or BPM Monitor): the first row of Setup.
    if (fn == Function::kBpmMonitor) {
      // BPM Monitor: only the display and the controls, and About.
      add(kSecSetup, "Setup", true);
      add(kFunction, "Function");
      add(kContrast, "Contrast");
      add(kSaver, "Screen Saver");
      add(kClose, "Menu Auto Close");
      add(kEncoder, "Encoder");
      add(kSecAbout, "About", true);
      add(kAboutVersion, "", false, true);
      add(kAboutWeb, "", false, true);
      add(kAboutLicense, "", false, true);
      add(kAboutSupport, "", false, true);
      add(kAboutMail, "", false, true);
      return n;
    }
    const bool master = fn == Function::kMasterClock;
    add(kSecClock, "Clock", true);
    add(kSource, "Source");
    if (ext) {
      add(kPpqn, "\u2937 Ext PPQN");
      add(kRatio, "\u2937 Ext Ratio");
      add(kExtStart, "\u2937 Ext Start");
    }
    add(kBar, "Bar");
    add(kSwing, "Swing");
    bool swing_mod = false;
    for (const Route &r : s_->global)
      swing_mod |= r.source != ModSource::kOff && r.target == (uint8_t)GlobalParam::kSwing;
    if (s_->clock.swing > kMinSwing || swing_mod) add(kSwingGrid, "\u2937 Swing Grid");
    add(kSecInputs, "Trigger Inputs", true);
    {
      static constexpr uint8_t kTrRows[kNumTrigIn] = {kTr1, kTr2, kTr3, kTr4};
      static constexpr uint8_t kCvRows[kNumCvIn] = {kCv1, kCv2, kCv3, kCv4};
      static const char *const kTrNames[kNumTrigIn] = {"TR1", "TR2", "TR3", "TR4"};
      static const char *const kCvNames[kNumCvIn] = {"CV1", "CV2", "CV3", "CV4"};
      bool start_shown = false, reset_shown = false, rot_shown = false;
      auto below = [&](InputRole r) {
        if (!start_shown && r == InputRole::kStart) {
          add(kStartMode, "\u2937 Start Mode");
          start_shown = true;
        } else if (!reset_shown && r == InputRole::kReset) {
          add(kReset, "\u2937 Reset at");
          reset_shown = true;
        } else if (!rot_shown && r == InputRole::kRotate) {
          add(kRotFirst, "\u2937 Rotate First");
          add(kRotLast, "\u2937 Rotate Last");
          rot_shown = true;
        }
      };
      for (int i = 0; i < kNumTrigIn; ++i) {
        add(kTrRows[i], kTrNames[i]);
        below(s_->tr_role[i]);
      }
      // Master Clock: no CV inputs, modulators, modulation or scales.
      if (master) goto setup_rows;
      add(kSecCvInputs, "CV Inputs", true);
      for (int i = 0; i < kNumCvIn; ++i) {
        add(kCvRows[i], kCvNames[i]);
        below(s_->cv_role[i]);
      }
    }
    // Modulators: one row each, a right press opens its page.
    add(kSecMods, "Modulators", true);
    add(kInt1, "Int 1");
    add(kInt2, "Int 2");
    add(kInt3, "Int 3");
    add(kInt4, "Int 4");
    // Modulation: eight connections for the whole module, a page each.
    add(kSecGlob, "Modulation", true);
    static const char *const kGlobNames[kMaxGlobalRoutes] = {"Mod 1", "Mod 2", "Mod 3", "Mod 4",
                                                              "Mod 5", "Mod 6", "Mod 7", "Mod 8"};
    for (int i = 0; i < kMaxGlobalRoutes; ++i) add((uint8_t)(kGlob1 + i), kGlobNames[i]);
    // Scales: three scales of your own for the Quantiser, the same in every preset; a
    // right press opens the keyboard.
    add(kSecScales, "Scales", true);
    add(kUser1, "User 1");
    add(kUser2, "User 2");
    add(kUser3, "User 3");
  setup_rows:
    add(kSecSetup, "Setup", true);
    add(kFunction, "Function");
    add(kContrast, "Contrast");
    add(kSaver, "Screen Saver");
    add(kClose, "Menu Auto Close");
    add(kEncoder, "Encoder");
    add(kPushBpm, "Push&Turn for BPM");
    add(kFill, "Output \"LEDs\"");
    add(kMonitorRow, "Monitor Screen");
    add(kSecAbout, "About", true);
    add(kAboutVersion, "", false, true);
    add(kAboutWeb, "", false, true);
    add(kAboutLicense, "", false, true);
    add(kAboutSupport, "", false, true);
    add(kAboutMail, "", false, true);
  } else if (function() == Function::kMasterClock) {
    // Master Clock: when the output fires and how long, and its groove.
    const OutputMode m = s_->out[sel_].mode;
    add(kOutput, "Output");
    add(kMode, "Mode");
    const bool grid = m == OutputMode::kClock;
    if (grid) add(kDivision, "Division");
    if (grid) add(kPhase, "Phase");
    if (m != OutputMode::kOff && m != OutputMode::kGate) {
      add(kSecWave, "Wave", true);
      add(kWidth, "Width");
    }
    if (grid) {
      add(kSecGroove, "Groove", true);
      add(kOutSwing, "Swing");
      add(kHumanise, "Humanise");
    }
    add(kSecActions, "Actions", true);
    if (act_undo_ != ActUndo::kNone) add(kUndoAct, act_undo_ == ActUndo::kCopy ? "Undo Copy" : "Undo Reset");
    add(kCopyTo, "Copy to");
    add(kResetOut, "Reset Parameters");
  } else {
    const OutputMode m = s_->out[sel_].mode;
    add(kOutput, "Output");
    add(kMode, "Mode");
    if (m == OutputMode::kStep) add(kStepEdit, kStepEditLabel);
    const bool grid = m == OutputMode::kClock || PatternMode(m);
    if (grid) add(kDivision, "Division");
    if (m == OutputMode::kStep) {
      add(kSteps, "Steps");
      add(kRests, "Rests");
      add(kRotate, "Rotate");
    }
    if (m == OutputMode::kEuclid) {
      add(kSteps, "Steps");
      add(kHits, "Hits");
      add(kRests, "Rests");
      add(kGhosts, "Ghosts");
      add(kRotate, "Rotate");
    }
    if (m == OutputMode::kTrigger) {
      add(kTrigSource, "Source");
      add(kLength, "Length");
    }
    if (HasProbability(m)) add(kProbability, "Probability");
    if (grid) add(kPhase, "Phase");
    if (m != OutputMode::kOff) {
      add(kSecWave, "Wave", true);
      const WaveShape sh = TakesShape(m) ? s_->out[sel_].shape : WaveShape::kPulse;
      if (TakesShape(m)) add(kShape, "Shape");
      if (sh == WaveShape::kSmoothRandom) add(kSmooth, "\u2937 Smooth");
      if (TakesRatchet(m, sh)) {
        add(kRatchet, "Ratchet");
        // Spacing: while Ratchet is on, or a connection can switch it on.
        const OutputConfig &oc = s_->out[sel_];
        if (oc.ratchet > 1 || FindRoute(oc, TargetKind::kParam, (uint8_t)OutputParam::kRatchet) >= 0)
          add(kSpacing, "\u2937 Spacing");
      }
      // Width: pulse width or length in ms, place of the peak, hold, decay …; not with Gate
      // and the shapes that have no width (Sine, Arch, S&H, Smooth Random)
      if (m != OutputMode::kGate && ShapeUsesWidth(sh)) add(kWidth, "Width");
      add(kLevel, "Level");
      add(kOffset, "Offset");
      add(kRange, "Range");
      add(kInvert, "Invert");
      // Quantiser: the voltage moves to the nearest note of a scale (1 V per octave).
      // Root only where it changes something.
      add(kSecQuant, "Quantiser", true);
      add(kScale, "Scale");
      if (s_->out[sel_].scale > 1) add(kRoot, "\u2937 Root");
    }
    // Groove: for outputs on the clock's own steps. Swing: Global follows System › Clock ›
    // Swing; Off keeps this output straight; or its own amount. Humanise rests while the
    // clock is external, which its value says.
    if (grid) {
      add(kSecGroove, "Groove", true);
      add(kOutSwing, "Swing");
      add(kHumanise, "Humanise");
      // Cohesion: while Humanise is on, or a connection can switch it on.
      const OutputConfig &oc = s_->out[sel_];
      if (oc.humanise > 0 || FindRoute(oc, TargetKind::kParam, (uint8_t)OutputParam::kHumanise) >= 0)
        add(kCohesion, "\u2937 Cohesion");
    }
    // Actions: copy this output to others, or reset it; the last action can be undone
    // while the list stays open.
    add(kSecActions, "Actions", true);
    if (act_undo_ != ActUndo::kNone) add(kUndoAct, act_undo_ == ActUndo::kCopy ? "Undo Copy" : "Undo Reset");
    add(kCopyTo, "Copy to");
    add(kResetOut, "Reset Parameters");
  }
  return n;
}

void Ui::ValueText(int id, char *buf, int size) const { ValueTextOf(*s_, id, buf, size, true); }

void Ui::ValueTextOf(const Settings &st, int id, char *buf, int size, bool with_pending) const {
  const Settings *s_ = &st;
  const ClockSettings &c = s_->clock;
  const OutputConfig &o = s_->out[sel_];
  const SetupPrefs &p = s_->setup;
  const bool mon = FunctionOf(p) == Function::kBpmMonitor;  // Contrast, Dim, Off of BPM Monitor
  switch (id) {
    case kFunction: {
      static const char *const kNames[kNumFunctions] = {"Full", "Master Clock", "BPM Monitor"};
      const int f = with_pending && pending_fn_ >= 0 ? pending_fn_ : (int)FunctionOf(p);
      snprintf(buf, size, "%s", kNames[f]);
      break;
    }
    case kSource: {
      const bool ext = with_pending && pending_src_ >= 0 ? pending_src_ == 1 : c.source == ClockSource::kExt;
      snprintf(buf, size, "%s", ext ? "Ext" : "Int");
      break;
    }
    case kPpqn: snprintf(buf, size, "%d", kExtPpqnValues[c.ppqn_index]); break;
    case kRatio: snprintf(buf, size, "%s", kExtRatios[c.ratio_index].label); break;
    case kExtStart: snprintf(buf, size, "%s", c.ext_start == ExtStart::kAuto ? "Auto" : "Manual"); break;
    case kBar: snprintf(buf, size, c.beats_per_bar == 1 ? "%d beat" : "%d beats", c.beats_per_bar); break;
    case kGlob1: case kGlob1 + 1: case kGlob1 + 2: case kGlob1 + 3: case kGlob1 + 4: case kGlob1 + 5:
    case kGlob1 + 6: case kGlob8: {
      const Route &r = s_->global[id - kGlob1];
      char src[12];
      if (r.source == ModSource::kOff) snprintf(buf, size, "Off \u2192");
      else snprintf(buf, size, "%s %s \u2192", ModSourceName(r.source, src, sizeof src), RangeOf((GlobalParam)r.target).name);
      break;
    }
    case kInt1: case kInt2: case kInt3: case kInt4: {
      static const char *const kShort[] = {"Sine", "Tri", "Ramp Up", "Ramp Dn", "Square", "S&H", "Smooth"};
      const IntModConfig &m = s_->intmod[id - kInt1];
      snprintf(buf, size, "%s %s \u2192", kShort[(int)m.type % 7], kIntModRates[m.rate % kNumIntModRates].label);
      break;
    }
    case kGSource: case kGTarget: case kGAmount: case kGOffset: case kGHold: case kGSlew:
      GlobValueText(st, id, buf, size);
      break;
    case kIntType: snprintf(buf, size, "%s", NameOf(s_->intmod[int_sel_].type)); break;
    case kIntSeed: snprintf(buf, size, "%d", s_->intmod[int_sel_].seed); break;
    case kIntRate: snprintf(buf, size, "%s", kIntModRates[s_->intmod[int_sel_].rate % kNumIntModRates].label); break;
    case kIntPhase: snprintf(buf, size, "%d%%", s_->intmod[int_sel_].phase); break;
    case kSwing:
      if (c.swing <= kMinSwing) snprintf(buf, size, "Off");
      else if (c.swing == kSwingTriplet) snprintf(buf, size, "66.7%%");
      else snprintf(buf, size, "%d%%", c.swing);
      break;
    case kSwingGrid: snprintf(buf, size, "%s", kSwingGrids[c.swing_grid % kNumSwingGrids].label); break;
    case kReset: snprintf(buf, size, "%s", kResetNames[(int)c.reset]); break;
    case kTr1: case kTr2: case kTr3: case kTr4:
      snprintf(buf, size, "%s", kRoleNames[(int)s_->tr_role[id - kTr1]]);
      break;
    case kCv1: case kCv2: case kCv3: case kCv4:
      snprintf(buf, size, "%s", kCvRoleNames[(int)s_->cv_role[id - kCv1]]);
      break;
    case kStartMode: snprintf(buf, size, "%s", s_->start_mode == StartMode::kGate ? "Gate" : "Trigger"); break;
    case kRotFirst: snprintf(buf, size, "%c", OutputChar(s_->rotate_first)); break;
    case kRotLast: snprintf(buf, size, "%c", OutputChar(s_->rotate_last)); break;
    case kContrast: snprintf(buf, size, "%d%%", mon ? p.mon_contrast : p.contrast); break;
    case kSaver: snprintf(buf, size, "%d min", kSaverMinutes[(mon ? p.mon_saver : p.saver_step) % kNumSaverSteps]); break;
    case kMonitorRow: snprintf(buf, size, "%s", monitor_next_ ? "On" : "Off"); break;
    case kHold: snprintf(buf, size, "%d ms", kHoldMs[p.hold_step]); break;
    case kClose:
      if (p.close_s) snprintf(buf, size, "%d s", p.close_s);
      else snprintf(buf, size, "Off");
      break;
    case kEncoder: {
      const int r = with_pending && pending_enc_ >= 0 ? pending_enc_ : p.encoder_reversed;
      snprintf(buf, size, "%s", r ? "Reversed" : "Normal");
      break;
    }
    case kFill:
      snprintf(buf, size, "%s", (function() == Function::kMasterClock ? p.master_fill : p.output_fill) ? "On" : "Off");
      break;
    case kPushBpm: snprintf(buf, size, "%s", p.push_bpm ? "Yes" : "No"); break;
    case kAboutVersion: snprintf(buf, size, "isochron v%s", TT_VERSION_SHOWN); break;
    case kAboutWeb: snprintf(buf, size, "www.rawmedium.org/isochron/"); break;
    case kAboutLicense: snprintf(buf, size, "Licence: GPLv3"); break;
    // "Support: isochron@rawmedium.org" is 138 px wide: two rows.
    case kAboutSupport: snprintf(buf, size, "Support:"); break;
    case kAboutMail: snprintf(buf, size, "isochron@rawmedium.org"); break;
    case kOutput: snprintf(buf, size, "%c", OutputChar(sel_)); break;
    case kModSource: case kModAmount: case kModOffset: case kModHold: case kModSlew:
    case kTrigAct0: case kTrigAct0 + 1: case kTrigAct0 + 2: case kTrigAct0 + 3: case kTrigAct0 + 4:
    case kTrigAct0 + 5: case kTrigAct0 + 6:
      ModValueText(st, id, buf, size);
      break;
    case kMode: snprintf(buf, size, "%s", kModeNames[(int)o.mode]); break;
    case kDivision: snprintf(buf, size, "%s", kDivisions[o.division].label); break;
    case kTrigSource: snprintf(buf, size, "%s", kSourceNames[o.trig_source]); break;
    case kLength:
      snprintf(buf, size, o.trig_length <= 4 ? "%s beat" : "%s beats", kTrigLengths[o.trig_length].label);
      break;
    case kSteps: snprintf(buf, size, "%d", o.steps); break;
    case kHits: snprintf(buf, size, "%d", o.hits); break;
    case kRests: snprintf(buf, size, "%d", o.rests); break;
    case kGhosts: snprintf(buf, size, "%d", o.ghosts); break;
    case kStepEdit:
      if (editing_ && edit_id_ == kStepEdit) snprintf(buf, size, "Save");
      else snprintf(buf, size, "\u2192");
      break;
    case kRotate: snprintf(buf, size, "%d", o.rotate); break;
    case kProbability: snprintf(buf, size, "%d%%", o.probability); break;
    case kPhase: snprintf(buf, size, "%d%%", o.phase); break;
    case kWidth:
      if (UsesPulseMs(o)) snprintf(buf, size, "%d ms", o.pulse_ms);
      else snprintf(buf, size, "%d%%", o.width);
      break;
    case kShape: snprintf(buf, size, "%s", kShapeNames[ShapeIndex(o.shape)]); break;
    case kScale: snprintf(buf, size, "%s", ScaleName(o.scale)); break;
    case kRoot: snprintf(buf, size, "%s", kNoteNames[o.root % 12]); break;
    case kUser1: case kUser2: case kUser3: {
      const int k = NoteCount(p.user_scale[id - kUser1]);
      if (!k) snprintf(buf, size, "Empty \u2192");
      else snprintf(buf, size, k == 1 ? "%d note \u2192" : "%d notes \u2192", k);
      break;
    }
    case kRatchet:
      if (o.ratchet > 1) snprintf(buf, size, "%d", o.ratchet);
      else snprintf(buf, size, "Off");
      break;
    case kInvert: snprintf(buf, size, "%s", o.invert ? "On" : "Off"); break;
    case kHumanise:
      if (!o.humanise) snprintf(buf, size, "Off");
      else if (s_->clock.source == ClockSource::kExt) snprintf(buf, size, "%d%% (off)", o.humanise);
      else snprintf(buf, size, "%d%%", o.humanise);
      break;
    case kCohesion:  // rests with Humanise while the clock is external
      if (s_->clock.source == ClockSource::kExt) snprintf(buf, size, "%d%% (off)", o.cohesion);
      else snprintf(buf, size, "%d%%", o.cohesion);
      break;
    case kOutSwing:
      if (o.swing == kOutSwingGlobal) snprintf(buf, size, "Global");
      else if (o.swing <= kOutSwingOff) snprintf(buf, size, "Off");
      else if (o.swing == kSwingTriplet) snprintf(buf, size, "66.7%%");
      else snprintf(buf, size, "%d%%", o.swing);
      break;
    case kSpacing: snprintf(buf, size, "%d%%", o.spacing); break;
    case kSmooth: snprintf(buf, size, "%d%%", o.smooth); break;
    case kLevel: snprintf(buf, size, "%d%%", o.level); break;
    case kOffset: snprintf(buf, size, "%d%%", o.offset); break;
    case kRange: snprintf(buf, size, "%s", kRanges[(int)o.range].label); break;
    default: buf[0] = 0; break;
  }
}

void Ui::Change(int id, int delta, uint32_t now_ms) {
  ClockSettings &c = s_->clock;
  OutputConfig &o = s_->out[sel_];
  SetupPrefs &p = s_->setup;
  // Turning clockwise always goes forward: the next row or entry, down a list; a larger
  // value; Division faster (its list runs from the slowest at the top to the fastest at
  // the bottom). Nothing turns round depending on where a list opened.
  if (id >= kModSource) {
    ChangeMod(id, delta, now_ms);
    return;
  }
  if (id == kMode || id == kShape || id == kScale || (id >= kTr1 && id <= kCv4)) delta = -delta;
  const int d1 = Sign(delta);  // lists of names move one step per click
  bool setup = false;
  switch (id) {
    // Source applies on confirm: Ext is saved first, while the clock is still
    // internal, so it is kept although an external clock never stops.
    case kSource: pending_src_ = d1 > 0 ? 1 : 0; return;
    // Function applies on confirm (see CommitPending).
    case kFunction:
      pending_fn_ = (int8_t)Step(pending_fn_ >= 0 ? pending_fn_ : (int)function(), d1, 0, kNumFunctions - 1);
      return;
    case kPpqn: c.ppqn_index = Step(c.ppqn_index, d1, 0, kNumPpqnValues - 1); break;
    case kRatio: c.ratio_index = Step(c.ratio_index, d1, 0, kNumExtRatios - 1); break;
    case kExtStart: c.ext_start = d1 > 0 ? ExtStart::kManual : ExtStart::kAuto; break;
    case kBar: c.beats_per_bar = Step(c.beats_per_bar, d1, kMinBeatsPerBar, kMaxBeatsPerBar); break;
    case kSwing: c.swing = (uint8_t)StepSwing(c.swing, delta, kMinSwing); break;
    case kSwingGrid: c.swing_grid = Step(c.swing_grid, d1, 0, kNumSwingGrids - 1); break;
    case kGSource: case kGTarget: case kGAmount: case kGOffset: case kGHold: case kGSlew:
      ChangeGlob(id, delta);
      break;
    case kIntType: {
      IntModConfig &m = s_->intmod[int_sel_];
      m.type = (IntModType)Step((int)m.type, d1, 0, (int)IntModType::kCount - 1);
      break;
    }
    case kIntSeed: s_->intmod[int_sel_].seed = Step(s_->intmod[int_sel_].seed, delta, 0, 255); break;
    case kIntRate: s_->intmod[int_sel_].rate = Step(s_->intmod[int_sel_].rate, d1, 0, kNumIntModRates - 1); break;
    case kIntPhase: s_->intmod[int_sel_].phase = Step(s_->intmod[int_sel_].phase, delta, 0, 100); break;
    case kReset: c.reset = Step(c.reset, d1, 0, 2); break;
    case kTr1: case kTr2: case kTr3: case kTr4: {
      const int n = id - kTr1;
      // Choice list in menu order from the top; turning right moves up.
      if (function() == Function::kMasterClock)
        s_->tr_role[n] = kMasterRoles[Step(MasterRoleIndex(s_->tr_role[n]), -d1, 0, kNumMasterRoles - 1)];
      else
        s_->tr_role[n] = kV01Roles[Step(RoleIndex(s_->tr_role[n]), -d1, 0, kNumV01Roles - 1)];
      const int moved = ClaimClockRole(*s_, n);
      if (moved >= 0) {
        char buf[24];
        snprintf(buf, sizeof(buf), "TR%d now Local", moved + 1);
        Info(buf, now_ms);
      }
      break;
    }
    case kCv1: case kCv2: case kCv3: case kCv4: {
      const int n = id - kCv1;
      s_->cv_role[n] = kCvRoles[Step(CvRoleIndex(s_->cv_role[n]), -d1, 0, kNumCvRoles - 1)];
      break;
    }
    case kStartMode: s_->start_mode = d1 > 0 ? StartMode::kGate : StartMode::kTrigger; break;
    case kRotFirst: s_->rotate_first = Step(s_->rotate_first, d1, 0, kNumOutputs - 1); break;
    case kRotLast: s_->rotate_last = Step(s_->rotate_last, d1, 0, kNumOutputs - 1); break;
    // BPM Monitor has its own Contrast and Screen Saver.
    case kContrast: {
      uint8_t &v = function() == Function::kBpmMonitor ? p.mon_contrast : p.contrast;
      v = (uint8_t)StepContrast(v, d1);
      setup = true;
      break;
    }
    case kSaver: {
      uint8_t &v = function() == Function::kBpmMonitor ? p.mon_saver : p.saver_step;
      v = Step(v, d1, 0, kNumSaverSteps - 1);
      setup = true;
      break;
    }
    case kHold: p.hold_step = Step(p.hold_step, d1, 0, kNumHoldSteps - 1); setup = true; break;
    case kClose: {
      // Off, then 2–20 s: one step down from 2 s gives Off, one up from Off gives 2 s.
      int v = p.close_s + d1;
      if (d1 > 0 && p.close_s == 0) v = kMinCloseS;
      if (d1 < 0 && v < kMinCloseS) v = 0;
      p.close_s = static_cast<uint8_t>(v > kMaxCloseS ? kMaxCloseS : v);
      setup = true;
      break;
    }
    case kEncoder:
      // Takes effect only when the cursor leaves the row (or the list closes),
      // so turning the knob that is being reversed does not flip back and forth.
      pending_enc_ = d1 > 0 ? 1 : 0;
      return;
    case kFill: (function() == Function::kMasterClock ? p.master_fill : p.output_fill) = d1 > 0 ? 1 : 0; break;
    case kPushBpm: p.push_bpm = d1 > 0 ? 1 : 0; setup = true; break;
    case kMonitorRow: monitor_next_ = d1 > 0; return;
    case kOutput: sel_ = Step(sel_, d1, 0, kNumOutputs - 1); break;
    case kMode:
      if (function() == Function::kMasterClock)
        o.mode = kMasterModes[Step(MasterModeIndex(o.mode), -d1, 0, kNumMasterModes - 1)];
      else
        o.mode = kV01Modes[Step(ModeIndex(o.mode), -d1, 0, kNumV01Modes - 1)];
      break;
    case kDivision: {  // right = faster; turning quickly jumps 2 or 4 steps
      const int a = delta < 0 ? -delta : delta;
      const int st = a >= 3 ? 4 : a == 2 ? 2 : 1;
      o.division = Step(o.division, -d1 * st, MinDivision(o.shape), kNumDivisionSteps - 1);
      break;
    }
    case kTrigSource: o.trig_source = Step(o.trig_source, d1, 0, kNumTrigSources - 1); break;
    case kLength: o.trig_length = Step(o.trig_length, d1, 0, kNumTrigLengths - 1); break;
    case kSteps: o.steps = Step(o.steps, d1, 1, kMaxEuclidSteps); FitEuclid(o); break;
    case kHits: o.hits = Step(o.hits, d1, 0, o.steps); FitEuclid(o); break;
    case kRests: o.rests = Step(o.rests, d1, 0, MaxEuclidRests(o.steps)); FitEuclid(o); break;
    case kGhosts: {
      const int free_steps = o.steps - o.hits;
      o.ghosts = Step(o.ghosts, d1, 0, free_steps);
      break;
    }
    case kRotate: {  // wraps round: past the end it starts again at 0
      const int len = o.steps + o.rests;
      o.rotate = (uint8_t)(((o.rotate + d1) % len + len) % len);
      break;
    }
    case kProbability: o.probability = Step(o.probability, delta, 0, 100); break;
    case kPhase: o.phase = Step(o.phase, delta, 0, 99); break;
    case kWidth:
      if (UsesPulseMs(o)) o.pulse_ms = Step(o.pulse_ms, delta, 1, 100);
      else o.width = Step(o.width, delta, 0, 100);
      break;
    case kShape:
      o.shape = kShapeList[Step(ShapeIndex(o.shape), -d1, 0, kNumWaveShapes - 1)];
      if (o.division < MinDivision(o.shape)) o.division = (uint8_t)MinDivision(o.shape);
      break;
    case kInvert: o.invert = d1 > 0; break;
    case kScale: o.scale = (uint8_t)Step(o.scale, -d1, 0, kNumScaleChoices - 1); break;
    case kRoot: o.root = (uint8_t)Step(o.root, delta, 0, 11); break;
    case kUser1: case kUser2: case kUser3: {
      uint16_t &u = p.user_scale[id - kUser1];
      if (delta > 0) u |= (uint16_t)(1u << scale_cur_);
      else u &= (uint16_t)~(1u << scale_cur_);
      setup = true;
      break;
    }
    case kRatchet: o.ratchet = Step(o.ratchet, delta, 1, kMaxRatchet); break;
    case kSpacing: o.spacing = Step(o.spacing, delta * 5, kMinSpacing, kMaxSpacing); break;
    case kSmooth: o.smooth = Step(o.smooth, delta, 0, 100); break;
    case kHumanise: o.humanise = Step(o.humanise, delta, 0, 100); break;
    case kCohesion: o.cohesion = Step(o.cohesion, delta, 0, 100); break;
    case kOutSwing: {
      const int i = o.swing == kOutSwingGlobal ? 0 : 1 + SwingRank(o.swing, kOutSwingOff);
      const int j = Step(i, delta, 0, 1 + SwingTop(kOutSwingOff));
      o.swing = j == 0 ? kOutSwingGlobal : (uint8_t)SwingAt(j - 1, kOutSwingOff);
      break;
    }
    case kStepEdit: {
      const int b = EuclidBase(o, step_cur_);
      if (b >= 0) {
        if (delta > 0) o.pattern |= 1u << b;
        else o.pattern &= ~(1u << b);
      }
      break;
    }
    case kLevel: o.level = Step(o.level, delta, 0, 100); break;
    case kOffset: o.offset = Step(o.offset, delta, 0, 100); break;
    case kRange: o.range = kRangeList[Step(RangeIndex(o.range), d1, 0, kNumRanges - 1)]; break;
    default: return;
  }
  MarkChanged();
  if (setup) setup_changed_ = true;
  // Hidden rows may have appeared or gone: keep the cursor on the same row.
  Row rows[kMaxRows];
  const int n = BuildRows(rows);
  for (int i = 0; i < n; ++i) if (rows[i].id == id) cursor_ = i;
  MoveCursor(0);
}

void Ui::CommitPending() {
  // Function: at once while the clock does not play; while it plays, the question
  // "Do you want to switch now?" first (Switch stops it).
  if (pending_fn_ >= 0) {
    if (pending_fn_ != (int)function()) {
      const rt::Snapshot snap = rt::Read();
      if (snap.transport == Transport::kStopped) fn_request_ = pending_fn_;
      else fn_ask_ = pending_fn_;
    }
    pending_fn_ = -1;
  }
  if (pending_src_ >= 0) {
    const ClockSource src = pending_src_ ? ClockSource::kExt : ClockSource::kInt;
    if (s_->clock.source != src) {
      s_->clock.source = src;
      if (src == ClockSource::kExt) save_first_ = true;
      MarkChanged();
    }
    pending_src_ = -1;
  }
  if (pending_enc_ >= 0) {
    if (s_->setup.encoder_reversed != pending_enc_) {
      s_->setup.encoder_reversed = (uint8_t)pending_enc_;
      MarkChanged();
      setup_changed_ = true;
    }
    pending_enc_ = -1;
  }
}

// After a switch of the function: back to its main screen with nothing open.
void Ui::FunctionChanged() {
  screen_ = Screen::kMain;
  editing_ = false;
  popup_ = -1;
  pending_fn_ = pending_src_ = pending_enc_ = -1;
  fn_ask_ = fn_request_ = -1;
  act_menu_ = false;
  act_confirm_ = ActConfirm::kNone;
  act_undo_ = ActUndo::kNone;
  monitor_next_ = false;
  monitor_page_ = 0;
  cursor_ = 0;
  first_ = 0;
  sel_ = 0;
  mute_pending_ = -1;
  before_ = *s_;
}

// ---- modulation: connection pages

int Ui::TargetOfRow(int id) const {
  switch (id) {
    case kMode: return (int)OutputParam::kMode;
    case kDivision: return (int)OutputParam::kDivision;
    case kSteps: return (int)OutputParam::kSteps;
    case kHits: return (int)OutputParam::kHits;
    case kRests: return (int)OutputParam::kRests;
    case kGhosts: return (int)OutputParam::kGhosts;
    case kRotate: return (int)OutputParam::kRotate;
    case kLength: return (int)OutputParam::kLength;
    case kProbability: return (int)OutputParam::kProbability;
    case kPhase: return (int)OutputParam::kPhase;
    case kShape: return (int)OutputParam::kShape;
    case kWidth: return UsesPulseMs(s_->out[sel_]) ? -1 : (int)OutputParam::kWidth;
    case kSmooth: return (int)OutputParam::kSmooth;
    case kHumanise: return (int)OutputParam::kHumanise;
    case kCohesion: return (int)OutputParam::kCohesion;
    case kOutSwing: return s_->out[sel_].swing == kOutSwingGlobal ? -1 : (int)OutputParam::kSwing;
    case kLevel: return (int)OutputParam::kLevel;
    case kOffset: return (int)OutputParam::kOffset;
    case kRange: return (int)OutputParam::kRange;
    case kInvert: return (int)OutputParam::kInvert;
    case kRatchet: return (int)OutputParam::kRatchet;
    case kSpacing: return (int)OutputParam::kSpacing;
    case kScale: return (int)OutputParam::kScale;
    case kRoot: return (int)OutputParam::kRoot;
    default: return -1;
  }
}

// A row with a connection: "~" before its value. "Output": a trigger action is set.
bool Ui::RowModulated(int id) const {
  const OutputConfig &o = s_->out[sel_];
  if (id == kOutput) {
    for (int a = 0; a < (int)TriggerAction::kCount; ++a)
      if (FindRoute(o, TargetKind::kTrigger, (uint8_t)a) >= 0) return true;
    return false;
  }
  const int t = TargetOfRow(id);
  return t >= 0 && FindRoute(o, TargetKind::kParam, (uint8_t)t) >= 0;
}

void Ui::OpenMod(int row_id, uint32_t now_ms) {
  (void)now_ms;
  if (editing_) AcceptEdit();
  CommitPending();
  popup_ = -1;
  mod_return_ = row_id;
  mod_target_ = row_id == kOutput ? -1 : TargetOfRow(row_id);
  screen_ = Screen::kMod;
  cursor_ = 0;
  first_ = 0;
  about_scroll_ = 0;
  MoveCursor(0);
}

void Ui::OpenIntMod(int i) {
  int_sel_ = i;
  screen_ = Screen::kIntMod;
  cursor_ = 0;
  first_ = 0;
  about_scroll_ = 0;
  MoveCursor(0);
}

void Ui::OpenGlobMod(int i) {
  glob_sel_ = i;
  screen_ = Screen::kGlobMod;
  cursor_ = 0;
  first_ = 0;
  about_scroll_ = 0;
  MoveCursor(0);
}

void Ui::GlobValueText(const Settings &st, int id, char *buf, int size) const {
  const Route &r = st.global[glob_sel_];
  if (r.source == ModSource::kOff) {
    snprintf(buf, size, id == kGSource ? "Off" : "");
    return;
  }
  switch (id) {
    case kGSource: ModSourceName(r.source, buf, (size_t)size); break;
    case kGTarget: snprintf(buf, size, "%s", RangeOf((GlobalParam)r.target).name); break;
    case kGAmount: snprintf(buf, size, r.amount > 0 ? "+%d%%" : "%d%%", r.amount); break;
    case kGOffset: snprintf(buf, size, r.offset > 0 ? "+%d%%" : "%d%%", r.offset); break;
    case kGHold: snprintf(buf, size, "%s", kHoldNames[(int)r.hold % 3]); break;
    case kGSlew:
      if (r.slew_ms) snprintf(buf, size, "%d ms", r.slew_ms);
      else snprintf(buf, size, "Off");
      break;
    default: buf[0] = 0; break;
  }
}

void Ui::ChangeGlob(int id, int delta) {
  Route &r = s_->global[glob_sel_];
  const int d1 = Sign(delta);
  switch (id) {
    case kGSource: {
      const int next = Step((int)r.source, d1, 0, kNumModSourcesOffered - 1);
      if (next == (int)r.source) return;
      if (next == 0) {
        r = Route();
      } else {
        if (r.source == ModSource::kOff) {
          r = Route();
          r.target = (uint8_t)GlobalParam::kBpm;
        }
        r.source = (ModSource)next;
      }
      break;
    }
    case kGTarget: {
      int k = 0;
      while (k < kNumGlobalTargets && (int)kGlobalTargets[k] != r.target) ++k;
      k = Step(k < kNumGlobalTargets ? k : 0, d1, 0, kNumGlobalTargets - 1);
      r.target = (uint8_t)kGlobalTargets[k];
      break;
    }
    case kGAmount: r.amount = Step(r.amount, delta, -100, 100); break;
    case kGOffset: r.offset = Step(r.offset, delta, -100, 100); break;
    case kGHold: r.hold = (HoldMode)Step((int)r.hold, d1, 0, 2); break;
    case kGSlew: r.slew_ms = Step(r.slew_ms, delta * 10, 0, kMaxSlewMs); break;
    default: return;
  }
  MarkChanged();
}

void Ui::GlobLiveText(char *buf, int size) const {
  const Route &r = s_->global[glob_sel_];
  buf[0] = 0;
  if (r.source == ModSource::kOff) return;
  switch ((GlobalParam)r.target) {
    case GlobalParam::kBpm: snprintf(buf, size, "~%d BPM", glob_.bpm); break;
    case GlobalParam::kMultiplier: snprintf(buf, size, "~%s", kTempoFactors[glob_.factor % 7].label); break;
    case GlobalParam::kSwing:
      if (glob_.swing <= kMinSwing) snprintf(buf, size, "~Off");
      else if (glob_.swing == kSwingTriplet) snprintf(buf, size, "~66.7%%");
      else snprintf(buf, size, "~%d%%", glob_.swing);
      break;
    case GlobalParam::kDensity: snprintf(buf, size, glob_.density > 0 ? "~+%d%%" : "~%d%%", glob_.density); break;
    case GlobalParam::kRotateFirst: snprintf(buf, size, "~%c", OutputChar(glob_.rotate_first)); break;
    case GlobalParam::kRotateLast: snprintf(buf, size, "~%c", OutputChar(glob_.rotate_last)); break;
    default: break;
  }
}

void Ui::ModValueText(const Settings &st, int id, char *buf, int size) const {
  const OutputConfig &o = st.out[sel_];
  const bool trig = id >= kTrigAct0;
  const int i = trig ? FindRoute(o, TargetKind::kTrigger, (uint8_t)(id - kTrigAct0))
                     : FindRoute(o, TargetKind::kParam, (uint8_t)(mod_target_ < 0 ? 0 : mod_target_));
  if (i < 0 || (!trig && mod_target_ < 0)) {
    snprintf(buf, size, id == kModSource || trig ? "Off" : "");
    return;
  }
  const Route &r = o.mod[i];
  switch (id) {
    case kModAmount: snprintf(buf, size, r.amount > 0 ? "+%d%%" : "%d%%", r.amount); break;
    case kModOffset: snprintf(buf, size, r.offset > 0 ? "+%d%%" : "%d%%", r.offset); break;
    case kModHold: snprintf(buf, size, "%s", kHoldNames[(int)r.hold % 3]); break;
    case kModSlew:
      if (r.slew_ms) snprintf(buf, size, "%d ms", r.slew_ms);
      else snprintf(buf, size, "Off");
      break;
    default: ModSourceName(r.source, buf, (size_t)size); break;  // Source, trigger actions
  }
}

void Ui::ChangeMod(int id, int delta, uint32_t now_ms) {
  OutputConfig &o = s_->out[sel_];
  const int d1 = Sign(delta);
  if (id == kModSource || id >= kTrigAct0) {
    // Source: Off, CV 1–4, TR 1–4, Out A–D, Int 1–4 (trigger actions: up to TR 4); right
    // moves on. Off deletes the connection.
    const bool trig = id >= kTrigAct0;
    if (!trig && mod_target_ < 0) return;
    const TargetKind kind = trig ? TargetKind::kTrigger : TargetKind::kParam;
    const uint8_t target = (uint8_t)(trig ? id - kTrigAct0 : mod_target_);
    int i = FindRoute(o, kind, target);
    const int cur = i >= 0 ? (int)o.mod[i].source : 0;
    int next = Step(cur, d1, 0, (trig ? kNumTrigSourcesOffered : kNumModSourcesOffered) - 1);
    auto cv = [](int v) { return v >= (int)ModSource::kCv1 && v <= (int)ModSource::kCv4; };
    if (trig && ActionNeedsTr((TriggerAction)target))
      while (cv(next)) next = d1 > 0 ? (int)ModSource::kTr1 : 0;
    if (next == cur) return;
    if (next == 0) {
      o.mod[i] = Route();
    } else {
      if (i < 0) {
        i = FreeRoute(o);
        if (i < 0) {
          Info("8 connections in use", now_ms);
          return;
        }
        Route r;
        r.kind = kind;
        r.target = target;
        r.hold = !trig && RhythmTarget((OutputParam)target) ? HoldMode::kStep : HoldMode::kTrack;
        o.mod[i] = r;
      }
      o.mod[i].source = (ModSource)next;
    }
  } else {
    const int i = mod_target_ < 0 ? -1 : FindRoute(o, TargetKind::kParam, (uint8_t)mod_target_);
    if (i < 0) return;
    Route &r = o.mod[i];
    switch (id) {
      case kModAmount: r.amount = Step(r.amount, delta, -100, 100); break;
      case kModOffset: r.offset = Step(r.offset, delta, -100, 100); break;
      case kModHold: r.hold = (HoldMode)Step((int)r.hold, d1, 0, 2); break;
      case kModSlew: r.slew_ms = Step(r.slew_ms, delta * 10, 0, kMaxSlewMs); break;
      default: return;
    }
  }
  MarkChanged();
  Row rows[kMaxRows];
  const int n = BuildRows(rows);
  for (int k = 0; k < n; ++k) if (rows[k].id == id) cursor_ = k;
  MoveCursor(0);
}

void Ui::MoveCursor(int delta) {
  Row rows[kMaxRows];
  const int n = BuildRows(rows);
  int c = cursor_;
  if (c >= n) c = n - 1;
  int last_sel = n - 1;
  while (last_sel > 0 && (rows[last_sel].section || rows[last_sel].info)) --last_sel;
  const int vis = HasPreview() ? kRowsPreview : kRowsPlain;
  if (delta) {
    // Below the last row that can be chosen (System: Monitor Screen), turning
    // further down scrolls the About lines into view one line at a time while
    // the cursor stays; turning back up scrolls back before the cursor moves.
    if (c == last_sel && delta > 0) {
      if (first_ < n - vis) {
        ++first_;
        ++about_scroll_;
      }
      delta = 0;
    } else if (c == last_sel && delta < 0 && about_scroll_ > 0) {
      --first_;
      --about_scroll_;
      delta = 0;
    } else {
      about_scroll_ = 0;
    }
  }
  if (delta) {
    int i = c;
    for (;;) {  // skip section and information rows
      i += delta;
      if (i < 0 || i >= n) break;
      if (!rows[i].section && !rows[i].info) { c = i; break; }
    }
    if (c != cursor_) CommitPending();
  }
  while (c < n - 1 && (rows[c].section || rows[c].info)) ++c;
  cursor_ = c;
  if (about_scroll_ > 0 && cursor_ == last_sel) {
    // The About lines are scrolled into view: keep the view as it is.
  } else {
    about_scroll_ = 0;
    if (cursor_ < first_) first_ = cursor_;
    if (first_ > 0 && rows[first_ - 1].section && first_ - 1 >= cursor_ - vis + 1) --first_;
    if (cursor_ >= first_ + vis) first_ = cursor_ - vis + 1;
  }
  if (first_ > n - vis) first_ = n - vis > 0 ? n - vis : 0;
  if (first_ < 0) first_ = 0;
}

namespace {
// Ticks of the preview: whole-pixel spacing (all gaps equal) and half a gap at
// each end, like cells with a tick in the middle, so the margins grow with the
// spacing instead of being left over. The count may differ by a few from the wish.
void TickLayout(int span, int wish, int &sp, int &n, int &start) {
  sp = (span + wish / 2 - 1) / wish;  // rounded, .5 down
  if (sp < 3) sp = 3;
  n = span / sp;
  start = (span - n * sp) / 2 + sp / 2;
}
}  // namespace

// Euclid pattern: one square per step – filled = hit, outline = empty step, the
// middle 2 x 2 = rest. Up to 8 steps 8 x 8 px, up to 12 steps 6 x 6 px, up to 16
// steps 4 x 4 px in one row; 17–32 steps in two rows of 16 (4 x 4 px), so that bars
// of 16 steps stand one above the other. Centred vertically between header and
// dotted line. The first step of each bar (counted from the start of the pattern)
// lacks its top left pixel. Ghosts change every pass and are not drawn. While the
// clock plays, a short line above the current step walks along (below it in the
// second row); paused it stays.
void Ui::DrawEuclid(Gfx &g, const OutputConfig &o) {
  const int len = EuclidLength(o);
  if (len <= 0) return;
  const int rows = len > 16 ? 2 : 1, per = rows == 2 ? 16 : len;
  const int sz = len <= 8 ? 8 : len <= 12 ? 6 : 4;
  const int pitch = sz == 8 ? 14 : sz == 6 ? 10 : 7;
  const int top = layout::kHeaderH, span = layout::kPreviewLine - top;
  const int x0 = 2 + (124 - (per * pitch - (pitch - sz))) / 2;
  const int y_one = top + (span - sz) / 2;
  const int y_two = top + (span - (4 + 2 + 4)) / 2;
  const Division &dv = kDivisions[o.division];
  const long bar_units = (long)s_->clock.beats_per_bar * dv.steps;
  const int c0 = (sz - 2) / 2;
  for (int i = 0; i < len; ++i) {
    const int r = i / per, x = x0 + (i % per) * pitch;
    const int y = rows == 1 ? y_one : y_two + r * 6;
    const bool hit = EuclidHit(o, i), rest = EuclidRest(o, i);
    const bool bar = ((long)i * dv.beats) % bar_units == 0;
    if (rest) {
      g.Fill(x + c0, y + c0, 2, 2);
      if (bar) g.Pixel(x + c0, y + c0, false);
    } else {
      if (hit) g.Fill(x, y, sz, sz);
      else g.Frame(x, y, sz, sz);
      // Ratchet: a hit square is cut into its parts by dark gaps (as many as fit).
      if (hit && o.ratchet > 1 && TakesRatchet(o.mode, o.shape)) {
        const int parts = o.ratchet < sz / 2 ? o.ratchet : sz / 2;
        for (int c = 1; c < parts; ++c) g.Fill(x + (c * sz + parts / 2) / parts, y, 1, sz, false);
      }
      if (bar) g.Pixel(x, y, false);
    }
    if (i == euclid_step_) g.HLine(x, (rows == 1 || r == 0) ? y - 2 : y + sz + 1, sz);
    if (editing_ && edit_id_ == kStepEdit && i == step_cur_) g.Frame(x - 2, y - 2, sz + 4, sz + 4);
  }
}

void Ui::DrawPreview(Gfx &g) {
  // One bar of the output, drawn as a pulse line between y 14 and 22. Level sets the
  // height of the pulses (Width already sets their width); at 0 % the output never
  // leaves its resting voltage, shown as a flat line. With modulation it shows what
  // plays now; while a value is being edited, the settings as set, like the row.
  const OutputConfig &o = RoutesInUse(s_->out[sel_]) && !editing_ ? live_[sel_] : s_->out[sel_];
  const int x0 = 2, x1 = 123, ylo = 22;
  if (PatternMode(o.mode)) {
    DrawEuclid(g, o);
    g.HLine(0, kPreviewLine, 124, true);
    return;
  }
  if (o.level == 0) {
    g.HLine(x0, ylo, x1 - x0 + 1);
    g.HLine(0, kPreviewLine, 124, true);
    return;
  }
  int lift = (int)lround((ylo - 14) * o.level / 100.0);
  if (lift < 1) lift = 1;
  const int yhi = ylo - lift;
  const int beats = s_->clock.beats_per_bar > 4 ? s_->clock.beats_per_bar : 4;
  if (TakesShape(o.mode)) {
    // Clock, Euclidean (squares, above), Bar Trigger and External Trigger with every shape:
    // 13 px tall (y 11–23), one bar wide. Clock uses scale B: from ÷4 to ×2 true to time, on
    // whole pixels per period; faster divisions add arcs only slowly, up to 15 at ×192;
    // slower ones show an ever smaller part of one arc, down to an eighth at ÷16384 – every
    // turn of the encoder changes the picture, the header shows the exact value. Each pixel
    // column draws the lowest and highest value of its time span, so peaks and thin pulses
    // always show at full height.
    const int w = x1 - x0 + 1, gy = 23;
    int glift = (int)lround(12 * o.level / 100.0);
    if (glift < 1) glift = 1;
    const int bar = s_->clock.beats_per_bar > 0 ? s_->clock.beats_per_bar : 4;
    const bool pulse = o.shape == WaveShape::kPulse;
    int rat = 1;
    auto shape_v = [&](double p, long k) -> double {
      double v;
      if (pulse) {
        double wd = o.width >= 100 ? 1.0 : (o.width < 2 ? 0.02 : o.width / 100.0);
        if (o.mode == OutputMode::kBarTrigger) wd = 0.08 / bar;
        if (o.mode == OutputMode::kBarTrigger && rat > 1) wd = wd * rat < 0.5 ? wd * rat : 0.5;
        v = p < wd ? 1 : 0;
      } else {
        const uint16_t sh = (uint16_t)(((uint32_t)(k + 7) * 2654435761u) >> 16);
        const uint16_t sh_prev = (uint16_t)(((uint32_t)(k + 6) * 2654435761u) >> 16);
        const uint16_t sh_pp = (uint16_t)(((uint32_t)(k + 5) * 2654435761u) >> 16);
        const uint16_t sh_next = (uint16_t)(((uint32_t)(k + 8) * 2654435761u) >> 16);
        v = WaveValue(o, p, sh, sh_prev, sh_pp, sh_next);
      }
      return o.invert ? 1 - v : v;
    };
    double per;
    if (o.mode == OutputMode::kClock) {
      auto real = [&](int i) { return (double)kDivisions[i].steps / kDivisions[i].beats * beats; };
      int ix2 = 0, id4 = 0;
      for (int i = 0; i < kNumDivisionSteps; ++i) {
        if (kDivisions[i].steps == 2 && kDivisions[i].beats == 1) ix2 = i;
        if (kDivisions[i].steps == 1 && kDivisions[i].beats == 4) id4 = i;
      }
      double shown = real(o.division);
      if (o.division < ix2) {
        shown = 9 + lround(6.0 * (ix2 - 1 - o.division) / (ix2 - 1));
        if (shown <= real(ix2)) shown = real(ix2) + 1;
      } else if (o.division > id4) {
        shown = 1.0 - 0.875 * (o.division - id4) / (double)(kNumDivisionSteps - 1 - id4);
      }
      if (shown > 15) shown = 15;
      per = shown >= 1.0 ? (double)(int)(w / shown) : w / shown;
    } else if (o.mode == OutputMode::kBarTrigger) {
      per = (double)w * bar / beats;
    } else {
      const TrigLength &l = kTrigLengths[o.trig_length];
      per = (double)w * l.beats / l.per / beats;
    }
    // S&H and Smooth Random slower than ÷2: two values; the jump sits in the middle
    // at ÷2 and moves right as the division gets slower (near the right edge at
    // ÷16384). Smooth Random: the first part of one glide, the whole glide at ÷2,
    // down to 1/8 of it at ÷16384.
    double rnd_jump = -1;
    if (o.mode == OutputMode::kClock &&
        (o.shape == WaveShape::kSampleHold || o.shape == WaveShape::kSmoothRandom)) {
      int id2 = 0;
      for (int i = 0; i < kNumDivisionSteps; ++i)
        if (kDivisions[i].steps == 1 && kDivisions[i].beats == 2) id2 = i;
      if (o.division > id2)
        rnd_jump = w * (0.5 + 0.45 * (o.division - id2) / (double)(kNumDivisionSteps - 1 - id2));
    }
    // Ratchet: each step drawn as its parts, as many as fit (at least 3 px each).
    rat = TakesRatchet(o.mode, o.shape) ? o.ratchet : 1;
    const double span = o.spacing / 100.0;
    {
      const int fit = (int)(per * span / 3.0);
      if (rat > fit) rat = fit < 1 ? 1 : fit;
    }
    // Humanise: the steps drawn as moved by a walk like the engine's (fixed seed), as a
    // share of the step: up to 50 ms at Amount 100 %, at most a quarter step.
    double hum_lim = 0;
    if (o.humanise > 0 && s_->clock.source != ClockSource::kExt &&
        o.mode == OutputMode::kClock && s_->clock.bpm > 0) {
      const Division &dv = kDivisions[o.division];
      const double step_s = o.mode == OutputMode::kBarTrigger ? 60.0 * bar / s_->clock.bpm
                                                              : 60.0 * dv.beats / dv.steps / s_->clock.bpm;
      hum_lim = HumaniseLimitMs(o.humanise) / 1000.0 / step_s;
      if (hum_lim > 0.25) hum_lim = 0.25;
    }
    auto val_x = [&](double xf) -> double {
      if (rnd_jump >= 0) {
        const double v0 = (((uint32_t)7 * 2654435761u) >> 16) / 65535.0;
        const double v1 = (((uint32_t)8 * 2654435761u) >> 16) / 65535.0;
        double v = v0;
        if (o.shape == WaveShape::kSmoothRandom) {
          const double q = 1.0 - 0.875 * (rnd_jump / w - 0.5) / 0.45;
          const double vb = (((uint32_t)6 * 2654435761u) >> 16) / 65535.0;
          const double va = (((uint32_t)9 * 2654435761u) >> 16) / 65535.0;
          v = SmoothRandom(xf / w * q, o.smooth / 100.0, vb, v0, v1, va);
        } else if (xf >= rnd_jump) {
          v = v1;
        }
        return o.invert ? 1 - v : v;
      }
      double xx = xf / per;
      if (o.mode == OutputMode::kClock) xx -= o.phase / 100.0;
      if (hum_lim > 0) xx -= HumaniseOffset((long)floor(xx), hum_lim);
      if (o.mode == OutputMode::kTrigger && xx >= 1.0) return o.invert ? 1.0 : 0.0;
      if (rat > 1) {
        const double st = floor(xx);
        const double q = (xx - st) / span * rat;
        if (q >= rat) {
          if (pulse) return o.invert ? 1.0 : 0.0;
          return shape_v(1.0 - 1e-6, (long)st * rat + rat - 1);
        }
        const long kq = (long)floor(q);
        return shape_v(q - kq, (long)st * rat + kq);
      }
      const long k = (long)floor(xx);
      return shape_v(xx - k, k);
    };
    // Quantiser: the curve in the steps of the scale. No lines for the notes: an octave
    // is only 2–3 px high here.
    const uint16_t qm = QuantMask(o.scale, o.root, s_->setup.user_scale);
    const RangeInfo &rg = kRanges[(int)o.range % kNumRanges];
    const double span_mv = (rg.max_mv - rg.min_mv) / 100.0;
    auto to_mv = [&](double v) {
      double mv = rg.min_mv + span_mv * (o.offset + o.level * v);
      return mv < rg.min_mv ? (double)rg.min_mv : mv > rg.max_mv ? (double)rg.max_mv : mv;
    };
    auto to_v = [&](double mv) { return o.level ? ((mv - rg.min_mv) / span_mv - o.offset) / o.level : 0.0; };
    auto quant = [&](double v) {
      if (!qm) return v;
      const double mv = to_mv(v);
      int best = 0;
      double bd = 1e9;
      for (int k = (int)floor(mv * 12 / 1000.0) - 6; k <= (int)floor(mv * 12 / 1000.0) + 7; ++k) {
        const double d = fabs(k * 1000.0 / 12 - mv);
        if ((qm >> (((k % 12) + 12) % 12) & 1) && d < bd) { bd = d; best = k; }
      }
      double q = to_v(best * 1000.0 / 12);
      return q < 0 ? 0.0 : q > 1 ? 1.0 : q;
    };
    int prev = -1;
    for (int x = x0; x <= x1; ++x) {
      double lo = 1, hi = 0, last = 0;
      for (int j = 0; j < 8; ++j) {
        const double v = quant(val_x(x - x0 + j / 8.0));
        if (v < lo) lo = v;
        if (v > hi) hi = v;
        last = v;
      }
      int ya = gy - (int)lround(hi * glift), yb = gy - (int)lround(lo * glift);
      if (prev >= 0) {
        if (prev < ya) ya = prev;
        if (prev > yb) yb = prev;
      }
      g.VLine(x, ya, yb - ya + 1);
      prev = gy - (int)lround(last * glift);
    }
    g.HLine(0, kPreviewLine, 124, true);
    return;
  }
  auto level_at = [&](double pos) -> bool {
    switch (o.mode) {
      case OutputMode::kClock: {
        const Division &d = kDivisions[o.division];
        const double r = (double)d.steps / d.beats;
        double x = pos * r - o.phase / 100.0;
        x -= floor(x);
        const double w = o.width >= 100 ? 1.0 : (o.width < 2 ? 0.02 : o.width / 100.0);
        return x < w;
      }
      case OutputMode::kGate: return true;
      case OutputMode::kBarTrigger: {
        const int bar = s_->clock.beats_per_bar > 0 ? s_->clock.beats_per_bar : 4;
        return fmod(pos, (double)bar) < 0.08;
      }
      case OutputMode::kStart: return pos < 0.08;
      case OutputMode::kStop: return pos > beats - 0.08;
      case OutputMode::kTrigger: {
        const TrigLength &l = kTrigLengths[o.trig_length];
        const double len = (double)l.beats / l.per * (o.width >= 100 ? 1.0 : o.width / 100.0);
        return pos < (len > 0.02 ? len : 0.02);
      }
      default: return false;
    }
  };
  // Clock with at least one period per bar: draw on a whole-pixel period so
  // that every pulse gets the same width (122 px / 16 periods would alternate
  // between 7 and 8 px). The pattern continues in whole periods up to the edge.
  int period = 0, high = 0, shift = 0;
  if (o.mode == OutputMode::kClock) {
    const Division &d = kDivisions[o.division];
    const double periods = (double)d.steps / d.beats * beats;
    // Too dense to draw (a period under 4 px): a solid bar with black ticks cut
    // 3 px up from its lower edge. 4 more ticks per doubling of the frequency, so
    // every division from about x8 to x192 looks different.
    if ((x1 - x0 + 1) / periods < 4.0 && o.width < 100) {
      g.Fill(x0, yhi, x1 - x0 + 1, ylo - yhi + 1);
      int ticks = (int)lround(4.0 * log2(periods / 16.0));
      if (ticks < 1) ticks = 1;
      int sp, n, start;
      TickLayout(x1 - x0 + 1, ticks, sp, n, start);
      for (int i = 0; i < n; ++i)
        for (int y = (ylo - 2 > yhi ? ylo - 2 : yhi + 1); y <= ylo; ++y) g.Pixel(x0 + start + i * sp, y, false);
      g.HLine(0, kPreviewLine, 124, true);
      return;
    }
    if (periods >= 1.0) {
      period = (int)((x1 - x0 + 1) / periods);
      if (period < 2) period = 2;
      const double w = o.width >= 100 ? 1.0 : (o.width < 2 ? 0.02 : o.width / 100.0);
      high = (int)(period * w + 0.5);
      if (high < 1) high = 1;
      if (high > period) high = period;
      shift = (int)(period * o.phase / 100.0 + 0.5);
    }
  }
  auto level_px = [&](int x) -> bool {
    if (period) {
      int k = (x - x0 - shift) % period;
      if (k < 0) k += period;
      return k < high;
    }
    return level_at((double)(x - x0) / (x1 - x0 + 1) * beats);
  };
  // Only whole periods, so that the last pulse is not cut at the edge.
  const int xe = period ? x0 + (x1 - x0 + 1) / period * period - 1 : x1;
  bool prev = level_px(x0);
  bool edge = false;
  for (int x = x0; x <= xe; ++x) {
    const bool h = level_px(x);
    if (h != prev) {
      g.VLine(x, yhi, ylo - yhi + 1);
      edge = true;
    }
    g.Pixel(x, h ? yhi : ylo);
    prev = h;
  }
  // Too slow to show a level change within the bar: light ticks 3 px up from the
  // lower edge, 4 more per halving of the frequency (the mirror of the dense bar:
  // x8 and /8 both get 4 ticks).
  if (!edge && o.mode == OutputMode::kClock && o.width < 100) {
    const Division &d = kDivisions[o.division];
    const double bars = (double)d.beats / d.steps / beats;  // bars per period
    if (bars > 1.0) {
      int ticks = (int)lround(4.0 * log2(bars));
      if (ticks < 1) ticks = 1;
      int sp, n, start;
      TickLayout(x1 - x0 + 1, ticks, sp, n, start);
      for (int i = 0; i < n; ++i) g.VLine(x0 + start + i * sp, ylo - 2, 3);
    }
  }
  g.HLine(0, kPreviewLine, 124, true);
}

void Ui::DrawList(Gfx &g, const rt::Snapshot &snap) {
  euclid_step_ = snap.eu_step[sel_];
  (void)snap;
  const bool out = screen_ == Screen::kOutput;
  const bool mod = screen_ == Screen::kMod;
  char buf[32];
  // Header: inverted bar with icon, title and (for outputs) what it puts out.
  g.Fill(0, 0, 128, kHeaderH);
  g.Icon(2, kHeaderTextY, out || mod ? font::Icon::kOut : font::Icon::kGear, true);
  if (mod) {  // connection page: "A Width" or "A Triggers", and "Mod"
    snprintf(buf, sizeof(buf), "%c %s", OutputChar(sel_),
             mod_target_ < 0 ? "Triggers" : RangeOf((OutputParam)mod_target_).name);
    g.Text(kTitleX, kHeaderTextY, buf, true);
    g.TextRight(125, kHeaderTextY, "Mod", true);
  } else if (screen_ == Screen::kGlobMod) {  // "Mod 1" and what it gives now, "~132 BPM"
    snprintf(buf, sizeof(buf), "Mod %d", glob_sel_ + 1);
    g.Text(kTitleX, kHeaderTextY, buf, true);
    GlobLiveText(buf, sizeof(buf));
    g.TextRight(125, kHeaderTextY, buf, true);
  } else if (screen_ == Screen::kIntMod) {  // "Int 1" and the voltage it gives now
    snprintf(buf, sizeof(buf), "Int %d", int_sel_ + 1);
    g.Text(kTitleX, kHeaderTextY, buf, true);
    const float bars = snap.beats_per_bar ? (float)(snap.pos / snap.beats_per_bar) : 0.0f;
    const float v = IntModVolts(s_->intmod[int_sel_], bars);
    snprintf(buf, sizeof(buf), "%+.1fV", v);
    g.TextRight(125, kHeaderTextY, buf, true);
  } else if (out) {
    snprintf(buf, sizeof(buf), "Output %c", OutputChar(sel_));
    g.Text(kTitleX, kHeaderTextY, buf, true);
    OutputInfo(sel_, buf, sizeof(buf));
    if (editing_ && edit_id_ == kStepEdit)
      snprintf(buf, sizeof(buf), "Edit %d/%d", step_cur_ + 1, EuclidLength(s_->out[sel_]));
    // "Clock ×4" / "Ext Trigger TR2": only the value after the mode; other modes in
    // full ("Bar Trigger" keeps both words).
    const OutputMode m = s_->out[sel_].mode;
    const char *sp = (m == OutputMode::kClock || m == OutputMode::kTrigger) ? strrchr(buf, ' ') : nullptr;
    g.TextRight(125, kHeaderTextY, sp ? sp + 1 : buf, true);
  } else {
    // The preset loaded or saved last, with a pencil once the settings differ.
    // When "P:<name>" does not fit beside "System", the word "System" makes room
    // (the gear on the left still says where you are); then everything fits.
    bool title = true;
    if (loaded_slot_ && presets_ && presets_->Has(loaded_slot_) && function() == Function::kFull) {  // no presets in the others
      const bool edited = !SamePreset(Current(), loaded_);
      const int right = edited ? 115 : 125;
      char p[kPresetNameLen + 4];
      snprintf(p, sizeof(p), "P:%s", presets_->Name(loaded_slot_));
      int room = right - (kTitleX + Gfx::TextWidth("System") + 6);
      if (Gfx::TextWidth(p) > room) {
        title = false;
        room = right - kTitleX;
      }
      for (int n = (int)strlen(p); n > 2 && Gfx::TextWidth(p) > room; --n) p[n - 1] = 0;
      g.TextRight(right, kHeaderTextY, p, true);
      if (edited) g.Icon(119, kHeaderTextY, font::Icon::kPencil, true);
    } else if (function() != Function::kFull) {
      // Master Clock and BPM Monitor: their name where Full shows the preset
      const char *fn = function() == Function::kMasterClock ? "Master Clock" : "BPM Monitor";
      if (Gfx::TextWidth(fn) > 125 - (kTitleX + Gfx::TextWidth("System") + 6)) title = false;
      g.TextRight(125, kHeaderTextY, fn, true);
    }
    if (title) g.Text(kTitleX, kHeaderTextY, "System", true);
  }
  if (out) DrawPreview(g);
  if (screen_ == Screen::kIntMod) DrawIntPreview(g, snap);
  Row rows[kMaxRows];
  const int n = BuildRows(rows);
  const bool prev = HasPreview();
  const int vis = prev ? kRowsPreview : kRowsPlain;
  for (int i = 0; i < vis && first_ + i < n; ++i) {
    const Row &r = rows[first_ + i];
    const int y = (prev ? kPrevRow0 : kRow0) + i * kRowH;
    if (r.info) {  // About: from the left, not selectable
      ValueText(r.id, buf, sizeof(buf));
      g.Text(kLabelX, y, buf);
      continue;
    }
    if (r.section) {
      const int w = Gfx::TextWidth(r.label);
      const int x = (122 - w) / 2;
      g.HLine(2, y + 3, x - 4, true);
      g.HLine(x + w + 3, y + 3, 120 - (x + w + 3), true);
      g.Text(x, y, r.label);
      continue;
    }
    ValueText(r.id, buf, sizeof(buf));
    // A pencil after the value marks what was changed since the list was opened
    // (exactly what holding an encoder would undo).
    char was[32];
    ValueTextOf(before_, r.id, was, sizeof(was), false);
    const bool edited = r.id != kOutput && strcmp(buf, was) != 0;
    const bool cur = first_ + i == cursor_;
    // Modulation: "~" and the value after modulation; while editing, the value as set.
    if (out && RowModulated(r.id) && !(cur && editing_)) {
      char live[30];
      if (r.id == kOutput) {
        snprintf(live, sizeof(live), "%.28s", buf);
      } else {
        Settings lv = *s_;
        lv.out[sel_] = live_[sel_];
        ValueTextOf(lv, r.id, live, sizeof(live), false);
      }
      snprintf(buf, sizeof(buf), "~%s", live);
    }
    // Ratchet: a step too short for the count plays fewer parts: the count set, an arrow and
    // the count played.
    if (out && r.id == kRatchet && !(cur && editing_)) {
      const OutputConfig &o = RoutesInUse(s_->out[sel_]) ? live_[sel_] : s_->out[sel_];
      const int bpm = snap.bpm > 0 ? snap.bpm : s_->clock.bpm;
      double beats;
      if (o.mode == OutputMode::kBarTrigger) {
        beats = s_->clock.beats_per_bar > 0 ? s_->clock.beats_per_bar : 4;
      } else if (o.mode == OutputMode::kTrigger) {
        const TrigLength &l = kTrigLengths[o.trig_length % kNumTrigLengths];
        beats = (double)l.beats / l.per;
      } else {
        const Division &d = kDivisions[o.division % kNumDivisionSteps];
        beats = (double)d.beats / d.steps;
      }
      const int played = bpm > 0 ? RatchetFit(o.ratchet, beats * 60e6 / bpm * o.spacing / 100.0) : o.ratchet;
      if (played != o.ratchet || buf[0] == '~') {
        // set -> played, 2 px between the three: "8→3", "8→Off"; modulated: the
        // value it is set to now, marked "~"
        const char *mod_mark = buf[0] == '~' ? "~" : "";
        char pl[8];
        if (played > 1) snprintf(pl, sizeof(pl), "%d", played);
        else snprintf(pl, sizeof(pl), "Off");
        if (played == o.ratchet) snprintf(buf, sizeof(buf), "~%s", pl);
        else snprintf(buf, sizeof(buf), "%s%d\u200A\u2192\u200A%s", mod_mark, o.ratchet, pl);
      }
    }
    // Browsing: the whole row inverted. Editing: only the value inverted, with
    // arrows for the right encoder, and a frame around the row.
    const bool row_inv = cur && !editing_;
    const bool val_inv = cur && editing_;
    if (row_inv) g.Fill(0, y - 1, 123, kRowH);
    if (val_inv) {
      const int vx = kValueEdge - Gfx::TextWidth(buf) - 7;
      g.Frame(0, y - 1, 123, kRowH);
      g.Fill(vx, y - 1, 123 - vx, kRowH);
      g.Icon(kValueEdge + 2, y, font::Icon::kArrR, true);
      g.Icon(vx + 1, y, font::Icon::kArrL, true);
    }
    g.Text(kLabelX, y, r.label, row_inv);
    // Name and value with no more than one space between them: a colon after the name,
    // so they do not read as one.
    if (buf[0]) {
      const int name_end = kLabelX + Gfx::TextWidth(r.label);
      const int value_x = val_inv ? kValueEdge - Gfx::TextWidth(buf) - 7 : kValueEdge - Gfx::TextWidth(buf) + 1;
      if (value_x - name_end <= 2 * Gfx::TextWidth(" ")) g.Text(name_end + 1, y, ":", row_inv);
    }
    g.TextRight(kValueEdge, y, buf, cur);
    if (IsActionRow(r.id)) g.Icon(kValueEdge + 2, y, font::Icon::kArrR, cur);
    if (edited) g.Icon(kPencilX, y + 1, font::Icon::kPencil, row_inv);
    // Modulation: the chosen row of the Output list shows an M with a triangle below
    // when holding the right encoder opens a connection page. The pencil has the
    // place first.
    else if (out && row_inv && (r.id == kOutput || TargetOfRow(r.id) >= 0)) {
      static const char *const kModMark[] = {"XX.XX", "X.X.X", "X...X", ".....", "XXXXX", ".XXX.", "..X.."};
      for (int dy = 0; dy < 7; ++dy)
        for (int dx = 0; dx < 5; ++dx)
          if (kModMark[dy][dx] == 'X') g.Pixel(kModMarkX + dx, y + dy, false);
    }
  }
  // Scroll bar.
  if (n > vis) {
    const int top = prev ? kPreviewLine + 1 : kHeaderH + 1;
    const int h = 64 - top;
    g.VLine(kScrollX, top, h, true);
    int th = h * vis / n;
    if (th < 4) th = 4;
    const int ty = top + (h - th) * first_ / (n - vis);
    g.Fill(kScrollX - 1, ty, 3, th);
  }
  if (popup_ >= 0 && cursor_ < n && rows[cursor_].id == popup_ && cursor_ >= first_ &&
      cursor_ < first_ + vis) {
    // The chosen value always sits in the middle of the display and the list scrolls
    // past it.
    constexpr int kPopupRowY = (Gfx::kH - kRowH) / 2 + 1;
    DrawPopup(g, kPopupRowY);
  }
}

// Int 1–4 page: the curve over two bars (dotted bar line between them) and a short mark
// above where the modulator stands now.
void Ui::DrawIntPreview(Gfx &g, const rt::Snapshot &snap) {
  constexpr int kHi = 12, kLo = 23, kW = 124;
  const IntModConfig &m = s_->intmod[int_sel_];
  int py = -1;
  for (int x = 0; x < kW; ++x) {
    const float v = IntModVolts(m, x * 2.0f / kW);
    int y = kLo - (int)((v + 5.0f) * (kLo - kHi) / 10.0f + 0.5f);
    if (y < kHi) y = kHi;
    if (y > kLo) y = kLo;
    if (py >= 0 && py != y) g.VLine(x, py < y ? py : y, (py < y ? y - py : py - y) + 1);
    g.Pixel(x, y);
    py = y;
  }
  for (int y = kHi - 1; y <= kLo + 1; y += 2) g.Pixel(kW / 2, y);
  const float bars = snap.beats_per_bar ? (float)(snap.pos / snap.beats_per_bar) : 0.0f;
  const int px = (int)(fmodf(bars, 2.0f) * kW / 2);
  g.HLine(px > 0 ? px - 1 : 0, 10, 3);
  g.HLine(0, kPreviewLine, 124, true);
}

bool Ui::HasPopup(int id) {
  return id == kMode || id == kDivision || id == kShape || id == kScale || (id >= kTr1 && id <= kCv4);
}

int Ui::PopupCount(int id) const {
  const bool master = function() == Function::kMasterClock;
  if (id == kMode) return master ? kNumMasterModes : kNumV01Modes;
  if (master && id >= kTr1 && id <= kTr4) return kNumMasterRoles;
  if (id == kShape) return kNumWaveShapes;
  if (id == kScale) return kNumScaleChoices;
  if (id == kDivision) return kNumDivisionSteps - MinDivision(s_->out[sel_].shape);
  if (id >= kCv1 && id <= kCv4) return kNumCvRoles;
  return kNumV01Roles;
}

// Position in the overlay, top = 0. Turning clockwise moves the choice down.
// Division: the slowest value at the top, so clockwise = faster. Names (Mode, Shape,
// roles): menu order from the top, so clockwise = the next entry.
int Ui::PopupPos(int id) const {
  const OutputConfig &o = s_->out[sel_];
  const bool master = function() == Function::kMasterClock;
  if (id == kMode) return master ? MasterModeIndex(o.mode) : ModeIndex(o.mode);
  if (master && id >= kTr1 && id <= kTr4) return MasterRoleIndex(s_->tr_role[id - kTr1]);
  if (id == kDivision) return PopupCount(id) - 1 - (o.division - MinDivision(o.shape));  // slowest at the top
  if (id == kShape) return ShapeIndex(o.shape);
  if (id == kScale) return o.scale;
  if (id >= kCv1 && id <= kCv4) return CvRoleIndex(s_->cv_role[id - kCv1]);
  return RoleIndex(s_->tr_role[id - kTr1]);
}

const char *Ui::PopupLabel(int id, int pos) const {
  const bool master = function() == Function::kMasterClock;
  if (id == kMode) return kModeNames[(int)(master ? kMasterModes[pos] : kV01Modes[pos])];
  if (master && id >= kTr1 && id <= kTr4) return kRoleNames[(int)kMasterRoles[pos]];
  if (id == kDivision) return kDivisions[PopupCount(id) - 1 - pos + MinDivision(s_->out[sel_].shape)].label;
  if (id == kShape) return kShapeNames[pos];
  if (id == kScale) return ScaleName(pos);
  if (id >= kCv1 && id <= kCv4) return kCvRoleNames[(int)kCvRoles[pos]];
  return kRoleNames[(int)kV01Roles[pos]];
}

void Ui::DrawPopup(Gfx &g, int row_y) {
  // Full height, right-aligned, in a closed frame like the other popups : white
  // lines on all four screen edges, one dark pixel inside and outside the frame,
  // the scroll bar inside it. Values and scroll bar stand 2 px further left than
  // in the list, to make room for the right edge line. The chosen value stays on
  // its row.
  constexpr int kInset = 2;
  constexpr int kEdge = kValueEdge - kInset;   // right edge of the values
  constexpr int kBarX = kScrollX - kInset;     // dotted scroll line
  const int id = popup_, count = PopupCount(id), pos = PopupPos(id);
  int maxw = 0;
  for (int k = 0; k < count; ++k) {
    const int w = Gfx::TextWidth(PopupLabel(id, k));
    if (w > maxw) maxw = w;
  }
  const int margin = Gfx::kW - 1 - kValueEdge;
  const int left = kEdge - maxw + 1 - margin;
  g.Fill(left - 1, 0, Gfx::kW - left + 1, Gfx::kH, false);
  constexpr int bar_r = kBarX - 3;
  // Mode: a thin dotted line between the groups, in 4 extra pixels between rows. Input
  // roles: one after the transport roles Start, Stop, Reset.
  constexpr int kSepH = 4;
  const bool master = function() == Function::kMasterClock;
  auto ends = [&](int k) {
    if (master && (id == kMode || (id >= kTr1 && id <= kTr4))) return false;
    if (id == kMode) return ModeGroupEnds(k);
    if (id == kScale) return k == 0 || k == kNumBuiltinScales;
    if (id >= kCv1 && id <= kCv4) return kCvRoles[k] == InputRole::kReset;
    if (id >= kTr1 && id <= kTr4) return kV01Roles[k] == InputRole::kReset;
    return false;
  };
  auto seps = [&](int a, int b) {
    int n = 0;
    for (int k = a; k < b; ++k) n += ends(k);
    return n;
  };
  for (int k = 0; k < count; ++k) {
    const int y = row_y + (k - pos) * kRowH + (k >= pos ? seps(pos, k) : -seps(k, pos)) * kSepH;
    if (ends(k) && k + 1 < count) {
      const int ly = y + kRowH - 1 + kSepH / 2;
      if (ly > 1 && ly < Gfx::kH - 2) g.HLine(left + 4, ly, bar_r - left - 6, true);
    }
    if (y < -kRowH || y >= Gfx::kH) continue;
    const bool cur = k == pos;
    if (cur) g.Fill(left + 2, y - 1, bar_r - (left + 2) + 1, kRowH);
    g.TextRight(kEdge, y, PopupLabel(id, k), cur);
    // Division: a small triangle pointing left marks ×1, the plain tempo.
    if (id == kDivision && count - 1 - k + MinDivision(s_->out[sel_].shape) == kDefaultDivision) {
      constexpr int kTriX = bar_r - 4;
      for (int c = 0; c < 3; ++c) g.Fill(kTriX + c, y + 3 - c, 1, 2 * c + 1, !cur);
    }
  }
  // One dark pixel inside the frame: rows cut off at the top and bottom keep clear of it.
  g.Fill(left + 1, 1, Gfx::kW - left - 2, 1, false);
  g.Fill(left + 1, Gfx::kH - 2, Gfx::kW - left - 2, 1, false);
  g.Fill(Gfx::kW - 2, 1, 1, Gfx::kH - 2, false);
  g.Frame(left, 0, Gfx::kW - left, Gfx::kH);
  // The scroll bar is always there and shows where the choice is in the list.
  const int y0 = 2, h = Gfx::kH - 4;
  g.VLine(kBarX, y0, h, true);
  int th = h / count;
  if (th < 3) th = 3;
  const int ty = y0 + (h - th) * pos / (count - 1);
  g.Fill(kBarX - 1, ty, 3, th);
}
