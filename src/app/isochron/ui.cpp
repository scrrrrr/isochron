// isochron – screens and controls of the firmware
// This part: shared names and helpers, the key events and polling; the rest is in the .inc files
// included at the end.
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "app/isochron/ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "config.h"
#include "engine/tap_tempo.h"
#include "hal/adc.h"
#include "hal/calibration.h"
#include "ui/labels.h"
#include "engine/mod_runner.h"
#include "ui/layout.h"

namespace tt {

namespace {

using namespace layout;

// Centres of the four outputs on the main screen (as in the manual's figures).
constexpr int kCx[kNumOutputs] = {80, 111, 80, 111};
constexpr int kCy[kNumOutputs] = {16, 16, 47, 47};  // 31 x 31 grid, centred vertically

constexpr uint32_t kInfoMs = 1500;     // short text at the bottom left
constexpr uint32_t kListTimeoutMs = 10000;
constexpr uint32_t kNoteMs = 1200;     // message over the Presets list
constexpr uint32_t kTapHoldMs = 2000;   // Play held this long opens tap tempo
constexpr uint32_t kBpmRegripMs = 1000;  // after Push&Turn for BPM: a click this soon opens nothing
constexpr uint32_t kTapFlashMs = 100;  // "TAP" per tap at a TR input with the role Tap
constexpr uint32_t kLitMs = 50;        // a pulse stays visible at least this long
// List values end here; after them come the arrow (cursor row) and the pencil.
constexpr int kValueEdge = 109;
constexpr int kPencilX = 116;
constexpr int kModMarkX = 117;  // modulation mark of the chosen Output list row

// Row ids of both lists.
enum RowId : uint8_t {
  // System list
  kFunction, kSecClock, kSource, kPpqn, kRatio, kExtStart, kBar, kSwing, kSwingGrid, kReset,
  kSecInputs, kTr1, kTr2, kTr3, kTr4, kCv1, kCv2, kCv3, kCv4, kStartMode, kRotFirst, kRotLast, kSecCvInputs,
  kSecSetup, kContrast, kSaver, kHold, kClose, kEncoder, kPushBpm, kFill, kMonitorRow, kSecAbout, kAboutVersion, kAboutWeb, kAboutLicense, kAboutSupport, kAboutMail,
  kSecMods, kInt1, kInt2, kInt3, kInt4, kIntType, kIntSeed, kIntRate, kIntPhase,
  kSecGlob, kGlob1, kGlob8 = kGlob1 + 7, kGSource, kGTarget, kGAmount, kGOffset, kGHold, kGSlew,
  kSecScales, kUser1, kUser2, kUser3,  // System › Scales
  // Output list
  kOutput, kMode, kDivision, kSteps, kHits, kRests, kGhosts, kRotate, kTrigSource, kLength, kProbability,
  kPhase, kSecWave, kShape, kRatchet, kSpacing, kWidth, kSmooth, kLevel, kOffset, kRange, kInvert,
  kSecQuant, kScale, kRoot,  // Output › Quantiser
  kSecGroove, kOutSwing, kHumanise, kCohesion, kStepEdit,  // Output › Groove › Swing
  kSecActions, kUndoAct, kCopyTo, kResetOut,  // Output › Actions
  // Connection page
  kModSource, kModAmount, kModOffset, kModHold, kModSlew,
  kTrigAct0,  // … kTrigAct0 + 6: Reset, Mute, Hold, Retrigger, Sample, Fill, Ratchet
};
const char *const kHoldNames[] = {"Track", "Step", "Bar"};
const char *const kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
// Quantiser: the name of a scale choice, 0 = Off, 1–18 the scales, 19–21 User 1–3.
const char *ScaleName(int i) {
  static const char *const kUser[kNumUserScales] = {"User 1", "User 2", "User 3"};
  if (i <= 0) return "Off";
  if (i <= kNumBuiltinScales) return kScales[i - 1].name;
  return kUser[(i - kNumBuiltinScales - 1) % kNumUserScales];
}
int NoteCount(uint16_t m) {
  int k = 0;
  for (int b = 0; b < 12; ++b) k += m >> b & 1;
  return k;
}

const char *const kModeNames[] = {"Clock", "Euclidean", "External Trigger", "Start", "Stop", "Gate", "Off", "Bar Trigger", "Step"};
// kMod: "Local" at a TR input, "Mod Input" at a CV input.
const char *const kRoleNames[] = {"Clock", "Start", "Stop", "Reset", "Rotate", "Tap", "Preset +", "Preset \xE2\x88\x92", "Local"};
const char *const kCvRoleNames[] = {"Clock", "Start", "Stop", "Reset", "Rotate", "Tap", "Preset +", "Preset \xE2\x88\x92", "Mod Input"};
const char *const kSourceNames[kNumTrigSources] = {"TR1", "TR2", "TR3", "TR4", "CV1", "CV2", "CV3", "CV4"};
const char *const kResetNames[] = {"on Trigger", "Next Beat", "Next Bar"};

const char *const kShapeNames[kNumWaveShapes] = {"Pulse",    "Soft Pulse", "Triangle", "Trapezoid",
                                                 "Sine",     "Arch",       "Exp Env",  "Log Env",
                                                 "S&H",      "Smooth Random"};

// Modes offered, in menu order, in groups divided by a thin dotted line: rhythms on the clock | bar and transport | own input | off.
constexpr const OutputMode *kV01Modes = kModeList;
// A dotted line follows these entries of the Mode list.
constexpr bool ModeGroupEnds(int k) { return k == 2 || k == 6 || k == 7; }
constexpr int kNumV01Modes = kNumModeList;

// Euclid: keeps Hits, Ghosts and Rotate inside what Steps and Rests allow.
void FitEuclid(OutputConfig &o) {
  if (o.steps < 1) o.steps = 1;
  if (o.hits > o.steps) o.hits = o.steps;
  if (o.rests > MaxEuclidRests(o.steps)) o.rests = (uint8_t)MaxEuclidRests(o.steps);
  const int free_steps = o.steps - o.hits;
  if (o.ghosts > free_steps) o.ghosts = (uint8_t)free_steps;
  const int len = o.steps + o.rests;
  if (o.rotate >= len) o.rotate = (uint8_t)(len - 1);
}
// Start, Stop and Bar Trigger put out a fixed pulse; Width sets it in ms (with
// Shape Pulse; a Triangle on Bar Trigger takes Width in %).
bool UsesPulseMs(const OutputConfig &o) {
  return o.mode == OutputMode::kStart || o.mode == OutputMode::kStop ||
         (o.mode == OutputMode::kBarTrigger && o.shape == WaveShape::kPulse);
}
bool HasProbability(OutputMode m) {
  return m == OutputMode::kClock || PatternMode(m) || m == OutputMode::kTrigger ||
         m == OutputMode::kBarTrigger;
}

template <typename T> T Step(T v, int delta, int lo, int hi) {
  int x = (int)v + delta;
  if (x < lo) x = lo;
  if (x > hi) x = hi;
  return (T)x;
}
int Sign(int d) { return d > 0 ? 1 : d < 0 ? -1 : 0; }

constexpr const char *kStepEditLabel = "\u2937 Edit Steps";
// Mode Step: how many of the Steps are set.
int StepCount(const OutputConfig &o) {
  int n = 0;
  for (int i = 0; i < o.steps; ++i) n += o.pattern >> i & 1u;
  return n;
}

int ModeIndex(OutputMode m) {
  for (int i = 0; i < kNumV01Modes; ++i) if (kV01Modes[i] == m) return i;
  return 0;
}
int RoleIndex(InputRole r) {
  for (int i = 0; i < kNumV01Roles; ++i) if (kV01Roles[i] == r) return i;
  return kNumV01Roles - 1;
}
int CvRoleIndex(InputRole r) {
  for (int i = 0; i < kNumCvRoles; ++i) if (kCvRoles[i] == r) return i;
  return kNumCvRoles - 1;
}
// Master Clock offers fewer modes and roles.
int MasterModeIndex(OutputMode m) {
  for (int i = 0; i < kNumMasterModes; ++i) if (kMasterModes[i] == m) return i;
  return 0;
}
int MasterRoleIndex(InputRole r) {
  for (int i = 0; i < kNumMasterRoles; ++i) if (kMasterRoles[i] == r) return i;
  return 0;
}

}  // namespace

void Ui::Init(Settings *s, PresetStore *presets) {
  s_ = s;
  presets_ = presets;
  for (int n = 0; n < kNumOutputs; ++n) live_[n] = s->out[n];
}

// ------------------------------------------------------------------ helpers

void Ui::Info(const char *text, uint32_t now_ms) {
  strncpy(info_, text, sizeof(info_) - 1);
  info_[sizeof(info_) - 1] = 0;
  info_until_ = now_ms + kInfoMs;
}

bool Ui::NoClockOutputs() const {
  for (const OutputConfig &o : s_->out)
    if (o.mode != OutputMode::kTrigger && o.mode != OutputMode::kOff) return false;
  return true;
}

void Ui::OutputInfo(int n, char *buf, int size) const {
  // With modulation: what plays now, marked "~" (as the rows)
  const bool mod = RoutesInUse(s_->out[n]) && !(live_[n] == s_->out[n]);
  const OutputConfig &o = mod ? live_[n] : s_->out[n];
  if (mod) {
    char inner[28];
    switch (o.mode) {
      case OutputMode::kClock: snprintf(inner, sizeof inner, "Clock ~%s", kDivisions[o.division].label); break;
      case OutputMode::kEuclid: snprintf(inner, sizeof inner, "Euclid ~%d/%d", o.hits, o.steps + o.rests); break;
      case OutputMode::kStep: snprintf(inner, sizeof inner, "Step ~%d/%d", StepCount(o), o.steps + o.rests); break;
      default: snprintf(inner, sizeof inner, "~%s", kModeNames[(int)o.mode]); break;
    }
    snprintf(buf, size, "%s", inner);
    return;
  }
  switch (o.mode) {
    case OutputMode::kClock:
      snprintf(buf, size, "Clock %s", kDivisions[o.division].label);
      break;
    case OutputMode::kTrigger:
      // "Ext Trig": "Ext Trigger TR1" is wider than the left half of the main screen
      snprintf(buf, size, "Ext Trig %s", kSourceNames[o.trig_source]);
      break;
    case OutputMode::kEuclid:
      snprintf(buf, size, "Euclid %d/%d", o.hits, o.steps + o.rests);
      break;
    case OutputMode::kStep:
      snprintf(buf, size, "Step %d/%d", StepCount(o), o.steps + o.rests);
      break;
    default:
      snprintf(buf, size, "%s", kModeNames[(int)o.mode]);
      break;
  }
}

// ------------------------------------------------------------------ events

void Ui::Handle(const Event &ev, uint32_t now_ms) {
  last_input_ms_ = now_ms;
  const uint8_t bit = 1u << (int)ev.ctl;
  const bool is_enc_press = (ev.ctl == Ctl::kEncL || ev.ctl == Ctl::kEncR) &&
                            (ev.type == EvType::kPress || ev.type == EvType::kLongPress);

  // "Do you want to switch now?": left press Cancel (nothing changes), right press Switch.
  // The transport buttons go on working; without an answer it closes like Cancel (Poll).
  if (fn_ask_ >= 0 && ev.ctl != Ctl::kButtonL && ev.ctl != Ctl::kButtonR) {
    if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) fn_ask_ = -1;
    else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
      fn_request_ = fn_ask_;
      fn_ask_ = -1;
    }
    if (ev.type == EvType::kLongPress) ignore_release_ |= bit;
    return;
  }
  // BPM Monitor plays nothing: the buttons do nothing. On its measuring screen the right
  // turn chooses the input, the left turn the PPQN, the left press opens System.
  if (function() == Function::kBpmMonitor && (ev.ctl == Ctl::kButtonL || ev.ctl == Ctl::kButtonR)) return;
  if (function() == Function::kBpmMonitor && screen_ == Screen::kMain) {
    if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
      s_->setup.mon_input = (uint8_t)Step(s_->setup.mon_input, Sign(ev.delta), 0, kNumTrigIn - 1);
      MarkChanged();
    } else if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncL) {
      s_->setup.mon_ppqn = (uint8_t)Step(s_->setup.mon_ppqn, Sign(ev.delta), 0, kNumPpqnValues - 1);
      MarkChanged();
    } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
      screen_ = Screen::kSystem;
      editing_ = false;
      cursor_ = 0;
      first_ = 0;
      about_scroll_ = 0;
      before_ = *s_;
      MoveCursor(0);
    } else if (ev.type == EvType::kLongPress) {
      ignore_release_ |= bit;
    }
    return;
  }

  // A button going down counts only on the tap tempo screen: each touch of the
  // left button is a tap, timed at the touch rather than at the release.
  if (ev.type == EvType::kDown) {
    if (ev.ctl == Ctl::kButtonL && screen_ != Screen::kTap) {  // start of a possible 2 s hold
      play_down_ms_ = now_ms;
      play_down_ = true;
    }
    if (screen_ == Screen::kTap && ev.ctl == Ctl::kButtonL && ntaps_ < 4) {
      taps_[ntaps_++] = now_ms;
      if (ntaps_ == 4) {
        TapTempo t;
        int bpm = 0;
        for (int i = 0; i < 4; ++i) bpm = t.Tap(taps_[i]);
        FinishTap(bpm);
        swallow_ |= bit;  // the release of this fourth tap must not start the clock
      }
    }
    return;
  }

  // Transport buttons work everywhere and never change the screen. Play acts when
  // it is let go before 2 s (held 2 s it opens tap tempo, see Poll); in tap tempo
  // its touches are taps instead. Stop acts when it is let go, however long it was held
  // (held, it waits for the right moment, e.g. the end of a bar).
  if (ev.ctl == Ctl::kButtonL && screen_ != Screen::kTap) {
    if (ev.type == EvType::kPress || ev.type == EvType::kRelease) {
      const bool act = play_down_;
      play_down_ = false;
      if (swallow_ & bit) {  // this touch opened tap tempo
        swallow_ &= ~bit;
        return;
      }
      if (act) rt::PostToggle();
    }
    return;  // its long press (Hold Time) means nothing
  }
  if (ev.ctl == Ctl::kButtonR) {
    if (ev.type == EvType::kPress || ev.type == EvType::kRelease) {
      if (screen_ == Screen::kTap) screen_ = Screen::kMain;  // stop also ends tap tempo
      const rt::Snapshot snap = rt::Read();
      if (snap.transport == Transport::kStopped) Info("Outputs 0 V", now_ms);
      rt::PostStop();
    }
    return;
  }

  // Both encoders pressed together open the Presets list. Their remaining press
  // and release events are ignored until each one has been let go.
  if (combo_lock_ & bit) {
    if (ev.type == EvType::kPress || ev.type == EvType::kRelease) combo_lock_ &= ~bit;
    return;
  }
  if (is_enc_press && screen_ == Screen::kMain && function() == Function::kFull) {  // no presets in Master Clock
    const Ctl other = ev.ctl == Ctl::kEncL ? Ctl::kEncR : Ctl::kEncL;
    if (Controls::held(other)) {
      OpenPresets();
      mute_pending_ = -1;
      combo_lock_ = (uint8_t)((1u << (int)Ctl::kEncL) | (1u << (int)Ctl::kEncR));
      if (ev.type == EvType::kPress) combo_lock_ &= ~bit;  // this one is already released
      return;
    }
  }
  // Mute: the long right press shows what will happen; it takes effect when the encoder is
  // let go, so it can be timed, e.g. right at the end of a bar.
  if (ev.type == EvType::kRelease && ev.ctl == Ctl::kEncR && mute_pending_ >= 0) {
    const int n = mute_pending_;
    mute_pending_ = -1;
    s_->out[n].mute = !s_->out[n].mute;
    MarkChanged();
  }
  if (ev.type == EvType::kRelease) {  // the end of a long press does nothing
    ignore_release_ &= ~bit;
    swallow_ &= ~bit;
    return;
  }
  if (swallow_ & bit) {  // the end of a touch that has already done its work
    swallow_ &= ~bit;
    if (bpm_turned_ && ev.ctl == Ctl::kEncL) {
      bpm_turned_ = false;
      bpm_release_ms_ = now_ms;
    }
    return;
  }

  // The monitor closes with any touch, and that touch does nothing else – except
  // turning the right encoder, which changes the page: anticlockwise the clock
  // check, clockwise the inputs and outputs. Without an input with the role Clock
  // it does nothing.
  if (screen_ == Screen::kMonitor) {
    if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
      if (ClockInput() >= 0 && ev.delta) monitor_page_ = ev.delta < 0 ? 1 : 0;
      return;
    }
    screen_ = Screen::kMain;
    monitor_page_ = 0;
    if (ev.type == EvType::kLongPress) ignore_release_ |= bit;
    return;
  }

  // Tap tempo: the left button taps (see kDown above); its click and long press
  // do nothing more. An encoder cancels.
  if (screen_ == Screen::kTap) {
    if (ev.ctl == Ctl::kButtonL) return;
    screen_ = Screen::kMain;
    return;
  }

  switch (screen_) {
    case Screen::kMain:
      if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncL) {
        // Push&Turn for BPM: the tempo changes only while the left encoder is held;
        // that press then opens nothing.
        const bool held = Controls::held(Ctl::kEncL);
        if (s_->clock.source == ClockSource::kExt) {
          Info("Ext clock", now_ms);
        } else if (s_->setup.push_bpm && !held) {
        } else {
          if (held) {
            swallow_ |= bit;
            bpm_turned_ = true;
          }
          s_->clock.bpm = Step(s_->clock.bpm, ev.delta, kMinBpm, kMaxBpm);
          MarkChanged();
        }
      } else if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
        const int n = Step(sel_, Sign(ev.delta), 0, kNumOutputs - 1);
        if (n != sel_) {
          sel_ = n;
          char buf[24];
          OutputInfo(sel_, buf, sizeof(buf));
          Info(buf, now_ms);
        }
      } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL && bpm_release_ms_ != 0 &&
                 now_ms - bpm_release_ms_ < kBpmRegripMs) {
      } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
        screen_ = Screen::kSystem;
        editing_ = false;
        cursor_ = 0;
        first_ = 0;
        about_scroll_ = 0;
        before_ = *s_;
        MoveCursor(0);
      } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
        screen_ = Screen::kOutput;
        editing_ = false;
        cursor_ = 1;
        first_ = 0;
        about_scroll_ = 0;
        before_ = *s_;
        MoveCursor(0);
      } else if (ev.type == EvType::kLongPress && ev.ctl == Ctl::kEncL) {
        ignore_release_ |= bit;  // does nothing
      } else if (ev.type == EvType::kLongPress && ev.ctl == Ctl::kEncR) {
        ignore_release_ |= bit;
        mute_pending_ = sel_;
        char name[8], buf[24];
        snprintf(buf, sizeof(buf), "%s %s", OutputName(sel_, name, sizeof(name)),
                 !s_->out[sel_].mute ? "muted" : "on");
        Info(buf, now_ms);
      }
      break;

    case Screen::kPresets:
      if (menu_n_ || confirm_ != PresetAct::kNone) HandlePresetMenu(ev, now_ms);
      else HandlePresets(ev, now_ms);
      break;

    case Screen::kPresetName:
      HandleName(ev, now_ms);
      break;

    case Screen::kTap:  // handled above
      break;

    case Screen::kSystem:
    case Screen::kOutput:
    case Screen::kMod:
    case Screen::kIntMod:
    case Screen::kGlobMod:
      if (screen_ == Screen::kOutput && (act_menu_ || act_confirm_ != ActConfirm::kNone)) HandleAction(ev);
      else HandleList(ev, now_ms);
      break;

    case Screen::kMonitor:
      break;
  }
}

// System and Output lists, rule "left = back, right = change and keep" . Browsing:
// left turn = row, left press = leave the list (everything kept), right turn =
// edit and change at once, right press = edit without changing. Editing (value
// inverted): right turn = change (heard at once), right press = keep, left press =
// back to the value before; left turn does nothing. A long left press goes back to
// the main screen from anywhere in the list, also while editing; a long right
// press does nothing. While editing no time limit, otherwise System › Auto Close.
void Ui::HandleList(const Event &ev, uint32_t now_ms) {
  Row rows[kMaxRows];
  const int n = BuildRows(rows);
  const bool editable = cursor_ < n && !rows[cursor_].section && !rows[cursor_].info;
  const int id = cursor_ < n ? rows[cursor_].id : -1;
  if (ev.type == EvType::kLongPress) {
    ignore_release_ |= 1u << (int)ev.ctl;
    if (ev.ctl == Ctl::kEncL) LeaveList();
    // Modulation: holding the right encoder on a row of the Output list opens its
    // connection page; on "Output" the trigger actions.
    else if (ev.ctl == Ctl::kEncR && screen_ == Screen::kOutput && editable && function() == Function::kFull &&
             (id == kOutput || TargetOfRow(id) >= 0)) OpenMod(id, now_ms);
    return;
  }
  // Mode Step, Edit: left turn moves the frame over the steps, right turn sets the step
  // (clockwise) or clears it; right press keeps, left press goes back to the pattern
  // before, a long left press keeps and leaves – as with every value.
  const bool step_edit = editing_ && edit_id_ == kStepEdit;
  // System › Scales, the same way: left turn chooses the key, right turn sets the note
  // (clockwise) or clears it.
  const bool scale_edit = editing_ && edit_id_ >= kUser1 && edit_id_ <= kUser3;
  if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncL) {
    if (step_edit) MoveStepCursor(Sign(ev.delta));
    else if (scale_edit) scale_cur_ = (int8_t)Step(scale_cur_, Sign(ev.delta), 0, 11);
    else if (!editing_) MoveCursor(Sign(ev.delta));
  } else if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
    if (!editable) return;
    if (id == kStepEdit && !editing_) return;
    if (id >= kUser1 && id <= kUser3 && !editing_) return;
    if (id >= kInt1 && id <= kInt4) return;
    if (id >= kGlob1 && id <= kGlob8) return;
    if (IsActionRow(id)) return;
    if (!editing_) BeginEdit(id);
    Change(id, ev.delta, now_ms);
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
    if (editing_) {
      RevertEdit();  // back: the old value
    } else if (screen_ == Screen::kIntMod || screen_ == Screen::kGlobMod) {  // back: to its row
      const int back = screen_ == Screen::kIntMod ? kInt1 + int_sel_ : kGlob1 + glob_sel_;
      screen_ = Screen::kSystem;
      Row sys[kMaxRows];
      const int m = BuildRows(sys);
      cursor_ = 1;
      first_ = 0;
      for (int i = 0; i < m; ++i) if (sys[i].id == back) cursor_ = i;
      MoveCursor(0);
    } else if (screen_ == Screen::kMod) {  // back: to the Output list, on the row it came from
      screen_ = Screen::kOutput;
      Row out[kMaxRows];
      const int m = BuildRows(out);
      cursor_ = 1;
      first_ = 0;
      for (int i = 0; i < m; ++i) if (out[i].id == mod_return_) cursor_ = i;
      MoveCursor(0);
    } else {
      LeaveList();  // back: to the main screen
    }
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
    if (editing_) {
      AcceptEdit();
      // Monitor On: confirming it opens the monitor at once.
      if (edit_id_ == kMonitorRow && monitor_next_) LeaveList();
    } else if (editable && id >= kInt1 && id <= kInt4) {
      OpenIntMod(id - kInt1);
    } else if (editable && id >= kGlob1 && id <= kGlob8) {
      OpenGlobMod(id - kGlob1);
    } else if (editable && IsActionRow(id)) {
      StartAction(id);
    } else if (editable) {
      BeginEdit(id);
      if (id == kStepEdit) {
        step_cur_ = -1;
        MoveStepCursor(1);
      }
      if (id >= kUser1 && id <= kUser3) scale_cur_ = 0;
    }
  }
}

void Ui::MoveStepCursor(int dir) {
  const OutputConfig &o = s_->out[sel_];
  const int len = EuclidLength(o);
  if (len <= 0) return;
  int i = step_cur_;
  for (int k = 0; k < len; ++k) {
    i = ((i + (dir ? dir : 1)) % len + len) % len;
    if (!EuclidRest(o, i)) break;
  }
  step_cur_ = i;
}

void Ui::BeginEdit(int id) {
  editing_ = true;
  edit_id_ = id;
  edit_before_ = *s_;
  edit_sel_ = sel_;
  popup_ = HasPopup(id) ? id : -1;  // the choice list stays open while editing
  popup_flip_ = false;
}

void Ui::AcceptEdit() {
  editing_ = false;
  popup_ = -1;
  if (edit_id_ == kEncoder || edit_id_ == kSource || edit_id_ == kFunction) CommitPending();
}

void Ui::RevertEdit() {
  editing_ = false;
  popup_ = -1;
  if (edit_id_ == kMonitorRow) monitor_next_ = false;
  pending_enc_ = -1;
  pending_src_ = -1;
  pending_fn_ = -1;
  sel_ = edit_sel_;
  if (memcmp(&edit_before_, s_, sizeof(Settings)) != 0) {
    *s_ = edit_before_;
    MarkChanged();
    setup_changed_ = true;
  }
  // Hidden rows may come back: keep the cursor on the same row.
  Row rows[kMaxRows];
  const int n = BuildRows(rows);
  for (int i = 0; i < n; ++i) if (rows[i].id == edit_id_) cursor_ = i;
  MoveCursor(0);
}

const char *Ui::cursor_label() const {
  static Row rows[kMaxRows];
  const int n = BuildRows(rows);
  return cursor_ < n ? rows[cursor_].label : "";
}

bool Ui::cursor_is_monitor() const {
  Row rows[kMaxRows];
  const int n = BuildRows(rows);
  return screen_ == Screen::kSystem && cursor_ < n && rows[cursor_].id == kMonitorRow;
}

void Ui::LeaveList() {
  act_menu_ = false;
  act_confirm_ = ActConfirm::kNone;
  act_undo_ = ActUndo::kNone;
  if (editing_) AcceptEdit();
  CommitPending();
  popup_ = -1;
  // System › Monitor On: the monitor shows once the System list is left; the row
  // is back on Off.
  screen_ = monitor_next_ && screen_ == Screen::kSystem ? Screen::kMonitor : Screen::kMain;
  monitor_next_ = false;
  monitor_page_ = 0;
}

void Ui::Poll(uint32_t now_ms) {
  // Play held for 2 s: tap tempo. The release of that touch does nothing.
  if (play_down_ && Controls::held(Ctl::kButtonL) &&
      (int32_t)(now_ms - play_down_ms_) >= (int32_t)kTapHoldMs) {
    play_down_ = false;
    swallow_ |= 1u << (int)Ctl::kButtonL;
    OpenTap(now_ms);
  }
  if (popup_ >= 0 && !IsList()) popup_ = -1;
  // The question of System › Function closes after Auto Close without an answer: Cancel.
  if (fn_ask_ >= 0 && s_->setup.close_s && now_ms - last_input_ms_ >= s_->setup.close_s * 1000u) fn_ask_ = -1;
  // The System and Output lists close by themselves after System › Auto Close , but never while
  // a value is being edited. Tap tempo and the preset list close after 10 s; the name editor
  // and the preset menus have no time limit.
  const bool list = IsList();
  const bool preset_menu = menu_n_ || confirm_ != PresetAct::kNone || move_src_;  // no time limit either
  const uint32_t idle = now_ms - last_input_ms_;
  const bool act_open = act_menu_ || act_confirm_ != ActConfirm::kNone;
  if (list && !editing_ && !act_open && s_->setup.close_s && idle >= s_->setup.close_s * 1000u) {
    LeaveList();
  } else if ((screen_ == Screen::kTap || (screen_ == Screen::kPresets && !preset_menu)) &&
             idle > kListTimeoutMs) {
    screen_ = Screen::kMain;
  }
  // Tap screen: two or three taps and a 2 s pause also set the tempo.
  if (screen_ == Screen::kTap && ntaps_ >= 2 && now_ms - taps_[ntaps_ - 1] > TapTempo::kTimeoutMs) {
    TapTempo t;
    int bpm = 0;
    for (int i = 0; i < ntaps_; ++i) t.Tap(taps_[i]);
    bpm = t.Timeout(now_ms);
    FinishTap(bpm);
  }
  // Tap input: every trigger is a tap (internal clock only).
  static TapTempo input_taps;
  uint32_t ms[8];
  const int n = rt::TakeTaps(ms, 8);
  if (n > 0 && s_->clock.source == ClockSource::kInt) tap_flash_until_ = now_ms + kTapFlashMs;
  for (int i = 0; i < n; ++i) {
    const int bpm = input_taps.Tap(ms[i]);
    if (bpm && s_->clock.source == ClockSource::kInt) {
      s_->clock.bpm = (uint16_t)bpm;
      MarkChanged();
    }
  }
  const int bpm = input_taps.Timeout(now_ms);
  if (bpm && s_->clock.source == ClockSource::kInt) {
    s_->clock.bpm = (uint16_t)bpm;
    MarkChanged();
  }
}

// The rest of the user interface, in this order (one translation unit, as before).
#include "ui_lists.inc"
#include "ui_presets.inc"
#include "ui_screens.inc"
