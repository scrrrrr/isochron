// isochron – firmware for Ornament & Crime with Teensy 4.0
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Master clock with four outputs.
// Power-on: start screen; hold the left encoder to restore the defaults.
#include <Arduino.h>
#include <EEPROM.h>
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "app/isochron/calibrate.h"
#include "app/isochron/runtime.h"
#include "app/isochron/ui.h"
#include "config.h"
#include "engine/functions.h"
#include "engine/presets.h"
#include "engine/screen_saver.h"
#include "engine/settings.h"
#include "engine/mod_runner.h"
#include "hal/adc.h"
#include "hal/calibration.h"
#include "hal/controls.h"
#include "hal/core.h"
#include "hal/preset_flash.h"
#include "hal/sh1106.h"
#include "hal/trig_in.h"
#include "engine/editor_link.h"
#include "ui/gfx.h"
#include "ui/mode_screen.h"
#include "ui/start_screen.h"

using namespace tt;

namespace {

Settings settings;
Ui ui;
PresetStore presets;
PresetFlash preset_flash(presets.records());
ScreenSaver saver;
bool panel_off = false, need_frame = false;
// The watched input (Clock check, BPM Monitor): pulses arriving, since when, their tempo.
bool watch_valid = false;
uint32_t watch_t0 = 0;
double watch_bpm = 0;
uint8_t last_contrast = 0;
bool save_pending = false;
uint32_t last_change_ms = 0;
Transport last_transport = Transport::kStopped;
constexpr uint32_t kSaveDelayMs = 2000;  // save 2 s after the last change, when not running
constexpr uint32_t kStopSaveMs = 1000;   // … and 1 s after the clock stopped

// ---- modulation: about once a millisecond the settings after modulation are
// worked out here and sent to the engine, only for outputs whose result
// changed. Trigger actions go by the interrupts (runtime.cpp).
ModRunner mod_runner;
OutputConfig mod_eff[kNumOutputs], mod_sent[kNumOutputs];
uint32_t mod_last_us = 0;
int32_t mod_bar = -1;
int32_t mod_beat = -1;
GlobalEff mod_glob;                      // System › Modulation after the last pass
int sent_tempo = -1, sent_swing = -1;    // what the engine has from it

void ModPass(uint32_t now_us) {
  ModFrame f;
  for (int ch = 0; ch < kNumCvIn; ++ch) f.cv_volts[ch] = Calibration::AdcToVolts(ch, Adc::value(ch));
  for (int n = 0; n < kNumTrigIn; ++n) f.tr_gate[n] = TrigIn::gate(n);
  // Out A–D and Int 1–4. The modulators go with the clock position: they stand while
  // paused and start again from bar 1 after Stop or Reset.
  const rt::Snapshot sn = rt::Read();
  // Hold Step: a step due within 15 ms counts as begun (the snapshot is up to 5 ms old, so
  // only when it is exactly the step after the one counted now).
  for (int n = 0; n < kNumOutputs; ++n) {
    const uint32_t now_count = rt::StepCount(n);
    f.steps[n] = sn.steps_ahead[n] == now_count + 1 ? sn.steps_ahead[n] : now_count;
  }
  for (int n = 0; n < kNumOutputs; ++n) f.out_volts[n] = sn.mv[n] * 0.001f;
  const float bars = sn.beats_per_bar ? (float)(sn.pos / sn.beats_per_bar) : 0.0f;
  for (int i = 0; i < kNumIntMods; ++i) f.int_volts[i] = IntModVolts(settings.intmod[i], bars);
  f.bar = mod_bar;
  f.beat = mod_beat;
  const float dt = (now_us - mod_last_us) * 1e-6f;
  mod_last_us = now_us;
  mod_runner.Tick(settings, f, dt > 0.1f ? 0.1f : dt, mod_eff, mod_glob);
  ui.SetLive(mod_eff);
  ui.SetLiveGlobal(mod_glob);
}

// A difference that gives the output a new rhythm, i.e. makes the engine plan it anew
// . Level, Offset, Width, Smooth, Range and Invert only change the voltage.
bool RhythmDiffers(const OutputConfig &a, const OutputConfig &b) {
  return a.mode != b.mode || a.division != b.division || a.steps != b.steps || a.hits != b.hits ||
         a.rests != b.rests || a.ghosts != b.ghosts || a.rotate != b.rotate || a.trig_length != b.trig_length ||
         a.phase != b.phase || a.probability != b.probability || a.shape != b.shape || a.ratchet != b.ratchet ||
         a.spacing != b.spacing || a.humanise != b.humanise || a.cohesion != b.cohesion || a.pattern != b.pattern || a.swing != b.swing;
}

// The settings as set, with the outputs after modulation (for PostConfig).
Settings Modulated() {
  Settings m = settings;
  for (int n = 0; n < kNumOutputs; ++n) m.out[n] = mod_eff[n];
  m.clock.bpm = (uint16_t)mod_glob.Tempo();
  m.clock.swing = (uint8_t)mod_glob.swing;
  sent_tempo = m.clock.bpm;
  sent_swing = m.clock.swing;
  return m;
}

void SendTriggerTable() {
  uint8_t t[kNumTrigActSources][kNumOutputs];
  TriggerTable(settings.out, t);
  rt::SetTriggerTable(t);
}

// ---- storage (EEPROM area after the calibration)
// A record is written values first, checksum last. If the power goes in between, the
// checksum no longer fits, but every value is still either the old or the new one. Such a
// record is taken all the same (its mark and size must be right, and every value is
// brought into its range as always) rather than thrown away; the start says "Settings
// restored" and the record is written afresh at once.
bool restored_any = false;   // for the message
bool restored_now = false;   // the record read last was such a one

// isochron's mark at the start of its part of the EEPROM. Without it, or with the number
// of another layout, bytes 128–1079 are cleared first: what O_C or Phazerville kept there,
// or an earlier layout, is never taken for settings. The calibration (0–127) stays.
struct LayoutMark { uint32_t magic; uint16_t layout; uint16_t check; };
constexpr uint32_t kLayoutMagic = 0x4F435349;  // "ISOC"
static_assert(sizeof(LayoutMark) == 8 && kLayoutAddr + 8 <= kLoadedSlotAddr, "the layout mark has 8 bytes");

bool EepromLayoutOk() {
  LayoutMark m;
  uint8_t *pm = reinterpret_cast<uint8_t *>(&m);
  for (size_t i = 0; i < sizeof m; ++i) pm[i] = EEPROM.read(kLayoutAddr + i);
  return m.magic == kLayoutMagic && m.layout == kEepromLayout && m.check == (uint16_t)~m.layout;
}

// Clears isochron's part of the EEPROM and writes the mark. Only while nothing plays.
void InitEepromLayout() {
  for (int a = kLayoutAddr; a < kEepromEnd; ++a) EEPROM.update(a, 0xFF);
  const LayoutMark m = {kLayoutMagic, kEepromLayout, (uint16_t)~kEepromLayout};
  const uint8_t *pm = reinterpret_cast<const uint8_t *>(&m);
  for (size_t i = 0; i < sizeof m; ++i) EEPROM.update(kLayoutAddr + i, pm[i]);
}

bool LoadSettings(Settings &s) {
  StoredHeader h;
  uint8_t *ph = reinterpret_cast<uint8_t *>(&h);
  for (size_t i = 0; i < sizeof(h); ++i) ph[i] = EEPROM.read(kSettingsAddr + i);
  if (h.magic != kSettingsMagic || h.size != sizeof(Settings)) return false;
  if (h.firmware != FirmwareId(TT_VERSION)) return false;  // new firmware: factory settings
  Settings tmp;
  uint8_t *pb = reinterpret_cast<uint8_t *>(&tmp);
  for (size_t i = 0; i < sizeof(Settings); ++i) pb[i] = EEPROM.read(kSettingsAddr + sizeof(h) + i);
  restored_now = SettingsChecksum(tmp) != h.checksum;
  restored_any |= restored_now;
  Sanitise(tmp);
  s = tmp;
  return true;
}

void SaveSetupPrefs(const SetupPrefs &p);

// Writes only the bytes that changed. Never while the clock runs (R1).
void SaveSettings(const Settings &s) {
  StoredHeader h = {kSettingsMagic, FirmwareId(TT_VERSION), (uint16_t)sizeof(Settings), SettingsChecksum(s)};
  const uint8_t *ph = reinterpret_cast<const uint8_t *>(&h);
  const uint8_t *pb = reinterpret_cast<const uint8_t *>(&s);
  for (size_t i = 0; i < sizeof(Settings); ++i) EEPROM.update(kSettingsAddr + sizeof(h) + i, pb[i]);
  for (size_t i = 0; i < sizeof(h); ++i) EEPROM.update(kSettingsAddr + i, ph[i]);
  SaveSetupPrefs(s.setup);
}

// The Setup preferences and the user scales (SetupPrefs) are kept across
// firmware updates in a record of their own, checked by its size and checksum rather than
// by the firmware version. SetupPrefs only ever grows at the end: a newer firmware reads
// the older, shorter record and keeps its own defaults for the rest; an older one reads
// the part it knows. Power crossing thumbs...
constexpr uint16_t kSetupMagic = 0x5350;  // 'SP'
struct SetupHeader { uint16_t magic; uint8_t size; uint8_t reserved; uint16_t checksum; };
static_assert(sizeof(SetupHeader) == 6, "SetupHeader has padding");
static_assert(kSettingsAddr + sizeof(StoredHeader) + sizeof(Settings) <= (size_t)kEepromEnd,
              "Settings no longer fit into the EEPROM");
static_assert(kSetupAddr + sizeof(SetupHeader) + sizeof(SetupPrefs) <= (size_t)kMasterAddr,
              "SetupPrefs grew into the Master Clock record of the EEPROM");
static_assert(sizeof(SetupPrefs) < 256, "SetupPrefs size is kept in one byte");

uint16_t SetupChecksum(const uint8_t *p, size_t n) {
  uint16_t c = 0x5A5A;
  for (size_t i = 0; i < n; ++i) c = (uint16_t)((c << 5 | c >> 11) ^ p[i]);
  return c;
}

bool LoadSetupPrefs(SetupPrefs &out) {
  SetupHeader h;
  uint8_t *ph = reinterpret_cast<uint8_t *>(&h);
  for (size_t i = 0; i < sizeof h; ++i) ph[i] = EEPROM.read(kSetupAddr + i);
  if (h.magic != kSetupMagic || h.size == 0 || kSetupAddr + sizeof h + h.size > (size_t)kMasterAddr) return false;
  uint8_t stored[255];
  for (size_t i = 0; i < h.size; ++i) stored[i] = EEPROM.read(kSetupAddr + sizeof h + i);
  restored_now = SetupChecksum(stored, h.size) != h.checksum;
  restored_any |= restored_now;
  SetupPrefs p;
  memcpy(&p, stored, h.size < sizeof p ? h.size : sizeof p);
  out = p;
  return true;
}

void SaveSetupPrefs(const SetupPrefs &p) {
  SetupHeader h = {kSetupMagic, (uint8_t)sizeof p, 0, 0};
  h.checksum = SetupChecksum(reinterpret_cast<const uint8_t *>(&p), sizeof p);
  const uint8_t *pp = reinterpret_cast<const uint8_t *>(&p);
  const uint8_t *ph = reinterpret_cast<const uint8_t *>(&h);
  for (size_t i = 0; i < sizeof p; ++i) EEPROM.update(kSetupAddr + sizeof h + i, pp[i]);
  for (size_t i = 0; i < sizeof h; ++i) EEPROM.update(kSetupAddr + i, ph[i]);
}

// The preset loaded or saved last, so the System title still shows "P:<name>" after
// switching off. Three bytes of the EEPROM: a mark, the slot and the slot
// inverted. Written only while the clock does not play (R1).
static_assert(kLoadedSlotAddr + 3 + 4 <= kSetupAddr, "the loaded-slot bytes (and the four of test 8) end before Setup");
constexpr uint8_t kLoadedSlotMark = 0xA7;
int stored_slot = 0;

int ReadLoadedSlot() {
  const uint8_t m = EEPROM.read(kLoadedSlotAddr), v = EEPROM.read(kLoadedSlotAddr + 1),
                inv = EEPROM.read(kLoadedSlotAddr + 2);
  if (m != kLoadedSlotMark || (uint8_t)~v != inv || v > kPresetSlots) return 0;
  return v;
}

void WriteLoadedSlot(int slot) {
  EEPROM.update(kLoadedSlotAddr + 1, (uint8_t)slot);
  EEPROM.update(kLoadedSlotAddr + 2, (uint8_t)~(uint8_t)slot);
  EEPROM.update(kLoadedSlotAddr, kLoadedSlotMark);
}

// Master Clock: its hidden preset "00" – included preset 33 with the values its menu shows –
// in a record of its own. Kept across firmware
// updates like the Setup record, checked by its size and checksum.
constexpr uint16_t kMasterMagic = 0x4D43;  // 'MC'
struct MasterHeader { uint16_t magic; uint16_t size; uint16_t checksum; uint16_t reserved; };
static_assert(kMasterAddr + sizeof(MasterHeader) + sizeof(MasterClockState) <= (size_t)kSpareAddr,
              "the Master Clock record grew out of its area of the EEPROM");

bool LoadMaster(MasterClockState &m) {
  MasterHeader h;
  uint8_t *ph = reinterpret_cast<uint8_t *>(&h);
  for (size_t i = 0; i < sizeof h; ++i) ph[i] = EEPROM.read(kMasterAddr + i);
  if (h.magic != kMasterMagic || h.size != sizeof(MasterClockState)) return false;
  MasterClockState t;
  uint8_t *pt = reinterpret_cast<uint8_t *>(&t);
  for (size_t i = 0; i < sizeof t; ++i) pt[i] = EEPROM.read(kMasterAddr + sizeof h + i);
  restored_now = SetupChecksum(pt, sizeof t) != h.checksum;
  restored_any |= restored_now;
  m = t;
  return true;
}

// Writes only the bytes that changed. Never while the clock runs (R1).
void SaveMaster(const MasterClockState &m) {
  const MasterHeader h = {kMasterMagic, (uint16_t)sizeof m,
                          SetupChecksum(reinterpret_cast<const uint8_t *>(&m), sizeof m), 0};
  const uint8_t *pm = reinterpret_cast<const uint8_t *>(&m);
  const uint8_t *ph = reinterpret_cast<const uint8_t *>(&h);
  for (size_t i = 0; i < sizeof m; ++i) EEPROM.update(kMasterAddr + sizeof h + i, pm[i]);
  for (size_t i = 0; i < sizeof h; ++i) EEPROM.update(kMasterAddr + i, ph[i]);
}

// The settings that play in function f, with the Setup preferences as they are: Full its
// Current State, Master Clock its hidden preset, BPM Monitor nothing at all.
void LiveLoad(Function f) {
  const SetupPrefs keep = settings.setup;
  switch (f) {
    case Function::kFull: {
      Settings t;
      DefaultSettings(t);
      if (LoadSettings(t)) settings = t;
      else DefaultSettings(settings);
      break;
    }
    case Function::kMasterClock: {
      MasterClockState m;
      restored_now = false;
      if (!LoadMaster(m)) MasterClockDefaults(m);
      MasterApply(m, settings);
      if (restored_now) {  // cut short when it was saved: written afresh (nothing plays)
        MasterTake(settings, m);
        SaveMaster(m);
      }
      break;
    }
    case Function::kBpmMonitor:
      MonitorSettings(settings);
      break;
  }
  settings.setup = keep;
}

// Keeps the settings where the current function keeps them. Never while the clock runs.
void SaveLive(const Settings &s) {
  switch (FunctionOf(s.setup)) {
    case Function::kFull:
      SaveSettings(s);
      break;
    case Function::kMasterClock: {
      MasterClockState m;
      MasterTake(s, m);
      SaveMaster(m);
      SaveSetupPrefs(s.setup);
      break;
    }
    case Function::kBpmMonitor:
      SaveSetupPrefs(s.setup);  // only the Setup and the values of BPM Monitor
      break;
  }
}

// Our brains might forget a complete shopping list, but they notice every single mess-up in a rhythm.
// So let's go into super nerd mode for the timing code.
// A flash write stops the processor, an erase for up to tens of ms (measured:
// EEPROM 35 ms, preset file 470 ms in all). Outputs in Mode External Trigger and the clock
// check go on while the clock is stopped, so a write waits until no pulse came for 1 s at
// a TR input that times something: the Clock input with Source Ext, or the source of an
// output in Mode External Trigger.
constexpr uint32_t kFlashQuietMs = 1000;

bool FlashQuiet(uint32_t now) {
  uint8_t used = 0;
  for (int n = 0; n < kNumTrigIn; ++n)
    if (settings.tr_role[n] == InputRole::kClock && settings.clock.source == ClockSource::kExt) used |= 1u << n;
  for (int o = 0; o < kNumOutputs; ++o)
    if (settings.out[o].mode == OutputMode::kTrigger && settings.out[o].trig_source < kNumTrigIn)
      used |= 1u << settings.out[o].trig_source;
  for (int n = 0; n < kNumTrigIn; ++n)
    if ((used & (1u << n)) && (int32_t)(now - rt::LastTrigMs(n)) < (int32_t)kFlashQuietMs) return false;
  return true;
}


CalStatus CurrentCalStatus() {
  if (!Calibration::loaded()) return CalStatus::kNone;
  return Calibration::stored_cv_scale() == 0 ? CalStatus::kCvDefault : CalStatus::kOk;
}

void ApplySetup() {
  const SetupPrefs &p = settings.setup;
  const bool mon = FunctionOf(p) == Function::kBpmMonitor;  // BPM Monitor: its own Screen Saver
  saver.Configure((uint32_t)kSaverMinutes[(mon ? p.mon_saver : p.saver_step) % kNumSaverSteps] * 60000u);
  Controls::set_hold_ms(kHoldMs[settings.setup.hold_step]);
}

uint8_t FullContrast() {
  const SetupPrefs &p = settings.setup;
  const int c = FunctionOf(p) == Function::kBpmMonitor ? p.mon_contrast : p.contrast;
  return (uint8_t)(c * 255 / 100);
}

// ---- Beat Scan, the screen saver (see screen_saver.h)
// It runs in the main loop and never waits. The next picture goes to the panel while it is
// dark, and only its part with the old and the new circle (two or four pages of 16 to 32
// columns). On the beat only two commands follow: Contrast and display on; 200 ms later
// display off.
BeatScan scan;  // the place is kept from one screen saver to the next

bool ScanStep(uint32_t now, const rt::Snapshot &snap) {
  static bool on = false, lit = false, ready = false, drawn = false;
  static int32_t beat = -1;
  static uint32_t lit_ms = 0, sent_before = 0;
  static uint8_t box[4];
  if (!saver.saving(now)) {
    if (on) {  // a touch, a start or a stop: the normal screen at once
      on = lit = false;
      Sh1106::SetContrast(last_contrast = FullContrast());
      Sh1106::SetPower(true);
      panel_off = false;
      need_frame = true;
    }
    return false;
  }
  // The beat: the clock's in Full and Master Clock, the measured tempo in BPM Monitor;
  // -1 while nothing plays (the display stays dark).
  const bool mon = FunctionOf(settings.setup) == Function::kBpmMonitor;
  int32_t b = -1;
  if (mon) {
    if (watch_valid && watch_bpm > 0) b = (int32_t)((double)(now - watch_t0) * watch_bpm / 60000.0);
  } else if (snap.transport == Transport::kPlaying) {
    b = (int32_t)floor(snap.pos);
  }
  if (!on) {
    on = true;
    lit = ready = drawn = false;
    beat = b;
    Sh1106::SetPower(false);
    panel_off = true;
  }
  if (lit && now - lit_ms >= 200) {
    Sh1106::SetPower(false);
    lit = false;
  }
  if (b >= 0 && b != beat) {
    beat = b;
    if (ready && Sh1106::frames_sent() != sent_before) {
      const int c = FullContrast() * 20 / 100;
      Sh1106::SetContrast((uint8_t)(c < 1 ? 1 : c));
      Sh1106::SetPower(true);
      lit = true;
      lit_ms = now;
      scan.Advance();
      ready = false;
    }
  }
  // The next picture, while the panel is dark: filled at the first beat of a bar.
  if (!lit && !ready) {
    if (uint8_t *f = Sh1106::BeginFrame()) {
      const int bpb = snap.beats_per_bar ? snap.beats_per_bar : 4;
      const bool bar = !mon && beat >= 0 && (beat + 1) % bpb == 0;
      scan.Draw(f, bar);
      uint8_t nb[4];
      scan.Box(nb[0], nb[1], nb[2], nb[3]);
      sent_before = Sh1106::frames_sent();
      if (!drawn) {
        Sh1106::EndFrame();
      } else {
        Sh1106::EndFrameWindow(box[0] < nb[0] ? box[0] : nb[0], box[1] > nb[1] ? box[1] : nb[1],
                               box[2] < nb[2] ? box[2] : nb[2], box[3] > nb[3] ? box[3] : nb[3]);
      }
      for (int i = 0; i < 4; ++i) box[i] = nb[i];
      drawn = ready = true;
    }
  }
  return true;
}

// ---- Restore Defaults: hold the left encoder at power-on for 3 s
void FactoryResetScreen(Gfx &g, float progress, bool done) {
  static const char *const kAsk[] = {"Deletes all settings.", "Calibration is kept."};
  static const char *const kDone[] = {"Defaults restored.", "Calibration is kept."};
  if (!done) DrawModeScreen(g, "Restore Defaults", kAsk, 2, "Release to cancel", progress);
  else DrawModeScreen(g, "Restore Defaults", kDone, 2, "Release to start", 1.0f);
}

// ---- USB serial mode: switched on with USB connected, e.g. out of the rack with
// the Teensy powered by the cable. The web editor reads and writes the presets;
// nothing is played. Ends only when the power goes.
EditorLink editor;
constexpr uint32_t kEditorSilentMs = 6000;

void EditorOut(const char *text, size_t len, void *) { Serial.write(text, len); }

void EditorInfo(ModuleInfo &m, void *) {
  m.board = "Teensy 4.0";
  m.cpu_mhz = (uint16_t)(F_CPU_ACTUAL / 1000000);
  uint32_t num = HW_OCOTP_MAC0 & 0xFFFFFF;
  if (num < 10000000) num *= 10;
  snprintf(m.serial, sizeof m.serial, "%lu", (unsigned long)num);
  m.cpu_temp_c = tempmonGetTemp();
  m.uptime_s = millis() / 1000;
  m.loaded = ReadLoadedSlot();
  m.unreadable = preset_flash.unreadable();
  preset_flash.Usage(m.mem_used_kb, m.mem_total_kb);
  m.mem_state = !preset_flash.ok()         ? "error"
                : preset_flash.damaged()   ? "damaged"
                : preset_flash.no_memory() ? "no memory"
                                           : "ok";
  const CalStatus cal = CurrentCalStatus();
  m.calibration = cal == CalStatus::kOk ? "ok" : cal == CalStatus::kCvDefault ? "cv default" : "none";
  m.crash_report = (bool)CrashReport;
}

// SYSTEM and ACTIVE: the Setup preferences with the user scales, and the settings that
// play now with the preset they came from. Written at once: in USB Serial Mode nothing
// plays.
void HookGetSystem(SetupPrefs &p, void *) { p = settings.setup; }
bool HookSetSystem(const SetupPrefs &p, void *) {
  settings.setup = p;
  Sanitise(settings);
  SaveSettings(settings);
  ApplySetup();
  return true;
}
void HookGetCurrent(Settings &s, int &from, bool &changed, void *) {
  s = settings;
  from = ReadLoadedSlot();
  changed = false;
  if (from > 0 && presets.Has(from)) {
    static Settings p;
    p = settings;
    presets.Load(from, p);
    changed = !SamePreset(p, settings);
  } else {
    from = 0;
  }
}
bool HookSetCurrent(const Settings &s, int from, void *) {
  const SetupPrefs keep = settings.setup;
  settings = s;
  settings.setup = keep;
  Sanitise(settings);
  SaveSettings(settings);
  WriteLoadedSlot(from);
  return true;
}

// The Teensy's crash report as text; printing it clears it.
class TextPrint : public Print {
public:
  TextPrint(char *buf, size_t size) : buf_(buf), size_(size) {}
  size_t write(uint8_t c) override {
    if (n_ + 1 < size_) buf_[n_++] = (char)c;
    return 1;
  }
  size_t n() const { return n_; }
private:
  char *buf_;
  size_t size_, n_ = 0;
};

size_t EditorCrash(char *text, size_t size, void *) {
  if (!CrashReport) return 0;
  TextPrint p(text, size);
  p.print(CrashReport);
  return p.n();
}

int log_back = 0, log_rows = 0;

void DrawSerialScreen(Gfx &g, uint32_t) {
  g.Clear();
  if (!editor.connected()) {
    const char *lines[2] = {"Open isochron web editor", "and press [Connect]."};
    DrawModeScreen(g, "USB Serial Mode", lines, 2, "Unplug USB to exit");
    return;
  }
  char who[32];
  snprintf(who, sizeof who, "Editor %s connected...", editor.client());
  if (Gfx::TextWidth(who) > Gfx::kW - 8) snprintf(who, sizeof who, "Editor connected...");
  const char *lines[EditorLink::kLogLines];
  const int n = editor.log_count();
  for (int i = 0; i < n; ++i) lines[i] = editor.log_line(i);
  const int rows = DrawModeLog(g, "USB Serial Mode", lines, n, who, log_back);
  if (log_back > 0 && rows > log_rows) {
    log_back += rows - log_rows;
    g.Clear();
    DrawModeLog(g, "USB Serial Mode", lines, n, who, log_back);
  }
  log_rows = rows;
  const int most = rows > kModeLogRows ? rows - kModeLogRows : 0;
  if (log_back > most) log_back = most;
}

// Called by the link before it starts: the screen is drawn and sent at once, so
// it shows while the flash is written.
void EditorBusy(EditorLink::Activity, void *) {
  const uint32_t now = millis();
  saver.OnControl(now);
  uint8_t *f = nullptr;
  while (!(f = Sh1106::BeginFrame()) && millis() - now < 40) {}
  if (!f) return;
  Gfx g(f);
  DrawSerialScreen(g, now);
  const uint32_t sent = Sh1106::frames_sent();
  Sh1106::EndFrame();
  while (Sh1106::frames_sent() == sent && millis() - now < 60) {}
}

// The screen saver in USB serial mode: after the time set in Setup the panel goes dark
// (no clock runs here, so no Beat Scan). Returns false while the panel is dark.
bool SerialSaver(uint32_t now) {
  if (saver.saving(now)) {
    if (!panel_off) { Sh1106::SetPower(false); panel_off = true; }
    return false;
  }
  if (panel_off) { Sh1106::SetPower(true); panel_off = false; }
  if (FullContrast() != last_contrast) Sh1106::SetContrast(last_contrast = FullContrast());
  return true;
}

[[noreturn]] void SerialMode() {
  rt::HoldOutputs(true);
  Core::SetEdgeMode(false);
  editor.Begin(&presets, TT_VERSION_SHOWN, EditorOut, nullptr);
  editor.SetBusy(EditorBusy);
  editor.SetModule(EditorInfo, EditorCrash);
  {
    ModuleHooks h;
    h.get_system = HookGetSystem;
    h.set_system = HookSetSystem;
    h.get_current = HookGetCurrent;
    h.set_current = HookSetCurrent;
    editor.SetHooks(h);
  }
  saver.Reset(millis());
  last_contrast = FullContrast();
  Sh1106::SetContrast(last_contrast);
  bool dtr = false, was_connected = false;
  uint32_t last_draw = 0, heard_ms = 0;
  for (;;) {
    const uint32_t now = millis();
    // Controls wake the display; the right encoder, below the scroll bar, scrolls the log
    // , clockwise to newer lines. A turn that only wakes the display does not scroll.
    Event ev;
    while (Controls::Next(ev)) {
      if (ev.type == EvType::kDown) continue;
      if (saver.OnControl(now)) continue;
      if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR && editor.connected()) {
        const int d = settings.setup.encoder_reversed ? -ev.delta : ev.delta;
        log_back -= d;
        if (log_back < 0) log_back = 0;
        last_draw = now - 50;
      }
    }
    const bool d = Serial.dtr();
    if (dtr && !d) editor.Reset();  // the editor closed the port: it says HELLO again
    dtr = d;
    int k = Serial.available();
    const bool heard = k > 0;
    for (; k > 0; --k) editor.Feed((char)Serial.read());
    if (heard) heard_ms = millis();
    if (editor.connected() && millis() - heard_ms > kEditorSilentMs) editor.Reset();
    if (editor.connected() && !was_connected) {
      saver.OnControl(now);
      log_back = log_rows = 0;
    }
    was_connected = editor.connected();
    if (SerialSaver(now) && now - last_draw >= 50) {
      if (uint8_t *f = Sh1106::BeginFrame()) {
        last_draw = now;
        Gfx g(f);
        DrawSerialScreen(g, now);
        Sh1106::EndFrame();
      }
    }
  }
}

// No rack power: the CV input stages have no ±12 V and read 0; in the rack an
// unpatched input reads about 2730. Only all four inputs at about −6.5 V or
// lower at power-on could look the same in the rack.
constexpr uint32_t kNoRackRaw = 200;
bool RackPowered() {
  for (int c = 0; c < 4; ++c)
    if (Adc::raw(c) >= kNoRackRaw) return true;
  return false;
}

}  // namespace

#ifdef TT_USB_DIAG
// Diagnosis: what tells rack power from a computer on USB at power-on? Shows the USB
// registers and the CV inputs for 10 s, then starts normally.
void UsbDiag() {
  auto reg = [](uint32_t a) { return *(volatile uint32_t *)a; };
  const uint32_t t_in = millis();
  const uint32_t vb0 = reg(0x400D81C0), ch0 = reg(0x400D81D0), ps0 = USB1_PORTSC1, fr0 = USB1_FRINDEX;
  uint32_t t_sof = 0, t_addr = 0, t_conf = 0, t_hs = 0;
  uint32_t adc[4] = {0, 0, 0, 0};
  const uint32_t t0 = millis();
  for (;;) {
    const uint32_t ms = millis() - t0;
    if (!t_sof && USB1_FRINDEX != fr0) t_sof = millis();
    if (!t_addr && (USB1_DEVICEADDR >> 25)) t_addr = millis();
    if (!t_conf && usb_configuration) t_conf = millis();
    if (!t_hs && ((USB1_PORTSC1 >> 26) & 3) == 2) t_hs = millis();
    if (ms == 300) for (int c = 0; c < 4; ++c) adc[c] = Adc::raw(c);
    if (ms > 10000) break;
    if (ms < 2000) continue;
    if (uint8_t *f = Sh1106::BeginFrame()) {
      Gfx g(f);
      g.Clear();
      char l[40];
      snprintf(l, sizeof l, "in %lu vb %02lX ch %02lX", (unsigned long)t_in, (unsigned long)(vb0 & 0xFF),
               (unsigned long)(ch0 & 0xFF));
      g.Text(0, 0, l);
      snprintf(l, sizeof l, "ps %08lX", (unsigned long)ps0);
      g.Text(0, 9, l);
      snprintf(l, sizeof l, "now vb %02lX ch %02lX", (unsigned long)(reg(0x400D81C0) & 0xFF),
               (unsigned long)(reg(0x400D81D0) & 0xFF));
      g.Text(0, 18, l);
      snprintf(l, sizeof l, "sof %lu adr %lu", (unsigned long)t_sof, (unsigned long)t_addr);
      g.Text(0, 27, l);
      snprintf(l, sizeof l, "hs %lu conf %lu", (unsigned long)t_hs, (unsigned long)t_conf);
      g.Text(0, 36, l);
      snprintf(l, sizeof l, "cv %lu %lu %lu %lu", (unsigned long)adc[0], (unsigned long)adc[1],
               (unsigned long)adc[2], (unsigned long)adc[3]);
      g.Text(0, 45, l);
      snprintf(l, sizeof l, "fr %lu  %lus", (unsigned long)(USB1_FRINDEX & 0x3FFF), (unsigned long)(ms / 1000));
      g.Text(0, 54, l);
      Sh1106::EndFrame();
    }
  }
}
#endif

// The Teensy calls this early in its start-up, before it waits 300 ms for USB: the outputs
// go to 0 V right away instead of keeping the DAC's power-on level until setup().
extern "C" void startup_middle_hook(void) { Core::OutputsToZeroEarly(); }

void setup() {
  // No Serial.begin(): it waits up to 0.75 s for a USB host.
  Core::InitHardware();
  // Not isochron's layout (a new Teensy, or O_C or Phazerville before): the area is
  // cleared before anything is read from it. Nothing plays yet: safe to write.
  if (!EepromLayoutOk()) InitEepromLayout();
  DefaultSettings(settings);
  restored_now = false;
  const bool settings_kept = LoadSettings(settings);
  const bool full_restored = restored_now;
  // The Setup record holds the newest Setup preferences and the function: Master Clock and
  // BPM Monitor write only that record, never the Current State of Full.
  restored_now = false;
  if (LoadSetupPrefs(settings.setup)) Sanitise(settings);
  // A record cut short when it was saved is written afresh (nothing plays yet).
  if (full_restored) SaveSettings(settings);
  else if (restored_now) SaveSetupPrefs(settings.setup);
  const Function boot_fn = FunctionOf(settings.setup);
  if (boot_fn != Function::kFull) LiveLoad(boot_fn);  // Master Clock or BPM Monitor from the start
  if (boot_fn == Function::kBpmMonitor) rt::WatchInput(settings.setup.mon_input);
  ApplySetup();
  Sh1106::SetPieceMode(true);
  Core::SetEdgeMode(true);
  ModPass(micros());
  for (int n = 0; n < kNumOutputs; ++n) mod_sent[n] = mod_eff[n];
  rt::Init(Modulated());
  SendTriggerTable();
  Core::Start(rt::CoreTick);
#ifdef TT_USB_DIAG
  UsbDiag();
#endif

  // Start screen; after 100 ms the controls are read (the button lines need a
  // few ms after power-on): left encoder = Restore Defaults, both buttons = self-test.
  const CalStatus cal = CurrentCalStatus();
  bool self_test = false, checked = false, factory = false, calibrate = false, usb_mode = false;
  constexpr uint32_t kCheckMs = 100;
  const uint32_t t0 = millis();
  for (;;) {
    const uint32_t ms = millis() - t0;
    if (!checked) {
      if (ms < kCheckMs) continue;
      checked = true;
      // Restore Defaults, calibration and the display test only from the rack: on USB power
      // alone the module goes to USB Serial Mode, whatever is held (no ±12 V).
      const bool rack = RackPowered();
      usb_mode = !rack;
      self_test = rack && Controls::held(Ctl::kButtonL) && Controls::held(Ctl::kButtonR);
      factory = rack && Controls::held(Ctl::kEncL);
      calibrate = rack && !factory && Controls::held(Ctl::kEncR);  // own calibration
    }
    if (factory || calibrate || usb_mode) break;
    if (StartScreenDone(ms - kCheckMs, self_test)) break;
    if (uint8_t *f = Sh1106::BeginFrame()) {
      Gfx g(f);
      g.Clear();
      DrawStartScreen(g, ms - kCheckMs, TT_VERSION_SHOWN, cal, self_test,
                      boot_fn == Function::kMasterClock  ? "Master Clock Mode"
                      : boot_fn == Function::kBpmMonitor ? "BPM Monitor Mode"
                                                         : nullptr);
      Sh1106::EndFrame();
    }
  }
  if (factory) {
    const uint32_t f0 = millis();
    bool done = false;
    while (Controls::held(Ctl::kEncL)) {
      const uint32_t held_ms = millis() - f0 + 100;
      if (!done && held_ms >= kFactoryResetHoldMs) {
        DefaultSettings(settings);  // also Function Full
        SaveSettings(settings);  // the clock is stopped: safe to write
        WriteLoadedSlot(0);      // no preset loaded any more
        MasterClockState m;      // Master Clock back to included preset 33
        MasterClockDefaults(m);
        SaveMaster(m);
        rt::WatchInput(-1);
        ApplySetup();
        ModPass(micros());
        for (int n = 0; n < kNumOutputs; ++n) mod_sent[n] = mod_eff[n];
        rt::PostConfig(Modulated());
        SendTriggerTable();
        done = true;
      }
      if (uint8_t *f = Sh1106::BeginFrame()) {
        Gfx g(f);
        g.Clear();
        FactoryResetScreen(g, (float)held_ms / kFactoryResetHoldMs, done);
        Sh1106::EndFrame();
      }
    }
  }
  if (calibrate) {
    // Calibration (right encoder held at power-on): the outputs belong to its screens;
    // the heartbeat writes them, the engine does not.
    rt::HoldOutputs(true);
    Core::SetEdgeMode(false);
    while (Controls::held(Ctl::kEncR)) {
      if (uint8_t *f = Sh1106::BeginFrame()) {
        Gfx g(f);
        g.Clear();
        static const char *const kWarm[] = {"Let isochron warm up", "for at least 10 min",
                                            "before calibrating."};
        DrawModeScreen(g, "Calibration", kWarm, 3, "Release to continue");
        Sh1106::EndFrame();
      }
    }
    Event e;
    while (Controls::Next(e)) {}
    CalibrationScreens cal;
    cal.Begin(settings.setup.encoder_reversed);
    uint32_t last = 0;
    while (!cal.done()) {
      const uint32_t now = millis();
      while (Controls::Next(e)) cal.Handle(e, now);
      cal.Poll(now);
      if (now - last >= 20) {
        if (uint8_t *f = Sh1106::BeginFrame()) {
          last = now;
          Gfx g(f);
          g.Clear();
          cal.Draw(g, now);
          Sh1106::EndFrame();
        }
      }
    }
    Core::SetEdgeMode(true);
    rt::HoldOutputs(false);
  }
  Event discard;
  while (Controls::Next(discard)) {}  // controls held during start-up do nothing afterwards
  presets.Begin(preset_flash.Begin() ? &preset_flash : nullptr);
  if (usb_mode) {
    if (FunctionOf(settings.setup) != Function::kFull) LiveLoad(Function::kFull);  // the editor edits Full
    SerialMode();
  }
  ui.Init(&settings, &presets);
  stored_slot = ReadLoadedSlot();
  if (settings_kept && stored_slot && FunctionOf(settings.setup) == Function::kFull)
    ui.RestoreLoaded(stored_slot, millis());
  if (restored_any) {
    // A save was cut short by switching off: the settings were taken as found.
    ui.Notice("Settings restored", millis());
  }
  if (!preset_flash.ok()) {
    ui.Notice("Preset memory error", millis());  // presets kept only until switched off
  } else if (preset_flash.damaged()) {
    ui.Notice("Preset list unreadable", millis());  // kept as /presets.bad
  } else if (preset_flash.no_memory()) {
    ui.Notice("Presets: no memory", millis());  // left as they are, nothing written
  } else if (preset_flash.unreadable()) {
    char b[32];
    const uint32_t m = preset_flash.unreadable();
    int count = 0, first = 0;
    for (int i = 0; i < 32; ++i)
      if (m >> i & 1u) { if (!count) first = i + 1; ++count; }
    if (count == 1) snprintf(b, sizeof b, "Preset %02d unreadable", first);
    else snprintf(b, sizeof b, "%d presets unreadable", count);
    ui.Notice(b, millis());
  }
  saver.Reset(millis());
  last_contrast = FullContrast();
  Sh1106::SetContrast(last_contrast);
}

// System › Function: stops the clock, keeps the settings of the function that ends where
// it keeps them, and plays those of the new one.
void SwitchFunction(Function to) {
  rt::PostStop();
  rt::PostStop();  // a second stop sets every output to 0 V
  ui.Unrotate();
  SaveLive(ui.Current());
  settings.setup.function = (uint8_t)to;
  LiveLoad(to);
  SaveSetupPrefs(settings.setup);
  ApplySetup();
  rt::WatchInput(to == Function::kBpmMonitor ? settings.setup.mon_input : -1);
  ModPass(micros());
  for (int n = 0; n < kNumOutputs; ++n) mod_sent[n] = mod_eff[n];
  rt::PostConfig(Modulated());
  SendTriggerTable();
  save_pending = false;
  ui.FunctionChanged();
  // Back in Full after a start in another function: the preset loaded last, as at power-on.
  if (to == Function::kFull && !ui.loaded_slot() && stored_slot) ui.RestoreLoaded(stored_slot);
  last_contrast = FullContrast();
  Sh1106::SetContrast(last_contrast);
}

void loop() {
  const uint32_t now = millis();

  // Controls: the screen saver gets every event first; a touch that only wakes
  // the display does nothing else. Start/Pause and Stop are the exception: they always
  // act, also on a dark display, which they wake at the same time.
  Event ev;
  while (Controls::Next(ev)) {
    const bool transport = ev.ctl == Ctl::kButtonL || ev.ctl == Ctl::kButtonR;
    // A button going down: the start of Play (acts when let go) and the taps of tap tempo.
    if (ev.type == EvType::kDown) {
      const bool asleep = saver.saving(now);
      if (transport && asleep) saver.OnControl(now);
      if (!asleep || transport) ui.Handle(ev, now);
      continue;
    }
    if (saver.OnControl(now) && !transport) continue;
    if (settings.setup.encoder_reversed && ev.type == EvType::kTurn) ev.delta = -ev.delta;
    ui.Handle(ev, now);
  }
  ui.Poll(now);
  // Inputs with the role Rotate.
  const int rotations = rt::TakeRotates();
  if (rotations && last_transport != Transport::kStopped) ui.Rotate(rotations);
  if (ui.TakeSaveFirst()) {
    // Source Ext confirmed: saved before the engine switches, so Ext survives switching
    // off although the external clock keeps the transport running.
    SaveLive(ui.Current());
  }
  if (ui.TakeSetupChanged()) ApplySetup();
  // System › Function confirmed: switch now.
  const int fn_to = ui.TakeFunctionRequest();
  if (fn_to >= 0) SwitchFunction((Function)fn_to);

  const rt::Snapshot snap = rt::Read();
  mod_bar = snap.transport == Transport::kPlaying ? HoldCount(snap.pos, snap.beats_per_bar, snap.bpm) : -1;
  mod_beat = snap.transport == Transport::kPlaying ? HoldCount(snap.pos, 1, snap.bpm) : -1;
  const uint32_t now_us = micros();
  if (ui.TakeChanged()) {
    ModPass(now_us);
    for (int n = 0; n < kNumOutputs; ++n) mod_sent[n] = mod_eff[n];
    rt::WatchInput(FunctionOf(settings.setup) == Function::kBpmMonitor ? settings.setup.mon_input : -1);
    rt::PostConfig(Modulated());
    SendTriggerTable();
    save_pending = true;
    last_change_ms = now;
  } else if (now_us - mod_last_us >= 1000) {
    ModPass(now_us);
    // R1: a change that gives an output a new rhythm goes to the engine at most every 10 ms
    // per output, and only one output's in each pass, so they never plan together. Level,
    // Width and the like go at once (they plan nothing). A new rhythm waits for the next
    // step anyway.
    static uint32_t rhythm_ms[kNumOutputs] = {};
    bool rhythm_sent = false;
    uint8_t mask = 0;
    for (int k = 0; k < kNumOutputs; ++k) {
      const int n = (int)((now + k) % kNumOutputs);
      if (mod_eff[n] == mod_sent[n]) continue;
      if (RhythmDiffers(mod_eff[n], mod_sent[n])) {
        if (rhythm_sent || now - rhythm_ms[n] < 10) continue;
        rhythm_sent = true;
        rhythm_ms[n] = now;
      }
      mask |= (uint8_t)(1u << n);
      mod_sent[n] = mod_eff[n];
    }
    // System › Modulation: a new tempo or swing goes to the engine like a turn of the
    // tempo encoder (whole BPM only, so at most when the number changes).
    static uint32_t last_tempo_us = 0;
    const bool ext = settings.clock.source == ClockSource::kExt;
    if (((!ext && mod_glob.Tempo() != sent_tempo) || mod_glob.swing != sent_swing) &&
        now_us - last_tempo_us >= 10000) {
      last_tempo_us = now_us;
      rt::PostConfig(Modulated(), true);
      for (int n = 0; n < kNumOutputs; ++n) mod_sent[n] = mod_eff[n];
    } else {
      rt::PostModulated(mod_eff, mask);
    }
  }
  // A fresh snapshot every 5 ms is plenty (the display draws every 20 ms). Asking
  // in every pass woke the edge interrupt thousands of times a second, and a
  // clock pulse arriving meanwhile had to wait for it (up to 8 us, R1).
  static uint32_t last_snap_ms = 0;
  if (now - last_snap_ms >= 5) {
    last_snap_ms = now;
    rt::RequestSnapshot();
  }

  // Screen saver: a start or stop of the clock counts like a touch (from outside it is
  // the only one); after the time set, Beat Scan takes the display.
  const bool playing = snap.transport == Transport::kPlaying;
  if (snap.transport != last_transport) saver.OnClockEvent(now);
  last_transport = snap.transport;
  if (snap.transport == Transport::kStopped) ui.Unrotate();  // Stop: every output back in its place
  const bool scanning = ScanStep(now, snap);
  if (!scanning && FullContrast() != last_contrast) {
    Sh1106::SetContrast(last_contrast = FullContrast());
    need_frame = true;
  }

  // Save 2 s after the last change, but never while the clock runs (R1), nor in the first
  // second after it stopped (Stop and Play again at once is not held up by a write), nor
  // while pulses come in that a flash write would delay.
  static uint32_t idle_since = 0;
  if (playing) idle_since = now;
  const bool flash_ok = !playing && now - idle_since >= kStopSaveMs && FlashQuiet(now);
  ui.SetFlashOk(flash_ok);
  const uint32_t save_delay = FunctionOf(settings.setup) == Function::kBpmMonitor ? 0 : kSaveDelayMs;
  if (save_pending && flash_ok && now - last_change_ms >= save_delay) {
    SaveLive(ui.Current());  // never the rotation
    save_pending = false;
  }
  // The preset loaded last belongs to Full: Master Clock and BPM Monitor leave it alone.
  const bool full = FunctionOf(settings.setup) == Function::kFull;
  if (flash_ok && full && ui.loaded_slot() != stored_slot) {
    stored_slot = ui.loaded_slot();
    WriteLoadedSlot(stored_slot);
  }
  // External tempo with its tenths for the main screen: four times a second.
  static uint32_t last_tempo_ms = 0;
  if (now - last_tempo_ms >= 250) {
    last_tempo_ms = now;
    ui.SetExtTempo(rt::ExtTempo(), now);
  }
  // Clock check: pulses at the Clock input evaluated ten times a second.
  static uint32_t last_watch_ms = 0;
  if (now - last_watch_ms >= 100) {
    last_watch_ms = now;
    const int pi = FunctionOf(settings.setup) == Function::kBpmMonitor ? settings.setup.mon_ppqn : settings.clock.ppqn_index;
    const ClockWatch::View &v = rt::WatchUpdate(kExtPpqnValues[pi % kNumPpqnValues]);
    // Pulses starting or stopping at the watched input: an external start or stop.
    if (v.valid != watch_valid) {
      saver.OnClockEvent(now);
      watch_valid = v.valid;
      watch_t0 = now;
    }
    watch_bpm = v.bpm;
    ui.SetClockWatch(v);
  }
  // Presets saved while the clock ran are written once it stops.
  if (presets.Pending() && flash_ok) presets.Flush();
  if (presets.TakeWriteErrors())
    ui.StoreError(!preset_flash.ok()            ? "no memory"
                  : *preset_flash.LastError() ? preset_flash.LastError()
                                              : "?",
                  now);

  static uint32_t last_draw = 0;
  if (scanning) return;  // Beat Scan draws itself
  if (now - last_draw < 20) return;
  uint8_t *f = Sh1106::BeginFrame();
  if (!f) return;
  last_draw = now;
  need_frame = false;
  Gfx g(f);
  g.Clear();
  ui.Draw(g, snap, now);
  Sh1106::EndFrame();
}
