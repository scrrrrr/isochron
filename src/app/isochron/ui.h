// isochron – screens and controls of the firmware
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Main screen (tempo left, outputs right), monitor, tap tempo, the System list,
// the Output list and the Presets list. In the System and Output lists the left
// encoder chooses the row and the right one changes the value; a click always
// takes you back (see the manual, "Basic operation").
#pragma once
#include <stdint.h>
#include "app/isochron/runtime.h"
#include "engine/mod_runner.h"
#include "engine/functions.h"
#include "engine/presets.h"
#include "engine/settings.h"
#include "hal/controls.h"
#include "ui/gfx.h"

namespace tt {

class Ui {
public:
  enum class Screen : uint8_t { kMain, kMonitor, kTap, kSystem, kOutput, kPresets, kPresetName, kMod, kIntMod, kGlobMod };
  enum class PresetAct : uint8_t { kNone, kUndo, kSave, kRename, kCopy, kPaste, kMove, kDelete };

  void Init(Settings *s, PresetStore *presets);
  // One control event (after the screen saver has let it through).
  void Handle(const Event &ev, uint32_t now_ms);
  // Regular work: taps from inputs, list timeout, tap timeout.
  void Poll(uint32_t now_ms);
  void Draw(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms);

  Screen screen() const { return screen_; }
  int preset_cursor() const { return preset_cursor_; }
  bool cursor_is_monitor() const;
  const char *cursor_label() const;
  int first_row() const { return first_; }
  // The name editor's wheel items: Save, Delete, the automatic name (only in an empty
  // name), then the characters of kNameChars.
  static constexpr int kNameSave = 0, kNameDelete = 1, kNameAuto = 2, kNameChar0 = 3;
  const char *name_text() const { return name_; }
  int name_item() const { return name_item_; }
  // Settings changed by the user since the last call (to save and to apply).
  bool TakeChanged() { const bool c = changed_; changed_ = false; return c; }
  bool TakeSetupChanged() { const bool c = setup_changed_; setup_changed_ = false; return c; }
  // A preset could not be written to flash: "Not stored" over the Presets list and
  // on the main screen, with the reason ("rename", "verify" …).
  void StoreError(const char *what, uint32_t now_ms);
  // Rotate input: moves the settings of outputs First–Last 'times' places on
  // (System › Rotate First / Last, taken when the rotation begins). Unrotate puts
  // them back (Stop). Current() is the settings without the rotation, for saving.
  void Rotate(int times);
  bool Unrotate();
  Settings Current() const;
  bool rotated() const { return rot_times_ != 0; }
  bool rows_full() const { return rows_full_; }
  // System › Function: the function isochron should switch to (0–2), confirmed by the
  // user; -1 = none. main.cpp stops the clock, keeps the settings of the function that
  // ends and loads those of the new one, then calls FunctionChanged.
  int TakeFunctionRequest() { const int f = fn_request_; fn_request_ = -1; return f; }
  void FunctionChanged();
  Function function() const { return FunctionOf(s_->setup); }
  bool asking() const { return fn_ask_ >= 0; }
  // Source Ext was confirmed: the settings are saved before the change goes to the
  // engine, so Ext is kept even if the clock never stops. Preset loaded or saved last
  // (0 = none). Kept over switching off: main.cpp stores the slot and gives it back at
  // power-on with RestoreLoaded.
  int loaded_slot() const { return loaded_slot_; }
  // now_ms: when the preset is unchanged, its name shows in the bar at the bottom of the
  // main screen for 2 s, as when it is chosen.
  void RestoreLoaded(int slot, uint32_t now_ms = 0);
  bool TakeSaveFirst() { const bool s = save_first_; save_first_ = false; return s; }
  // Settings after modulation (main loop, about once a millisecond): modulated rows
  // of the Output list show them, marked "~".
  void SetLive(const OutputConfig eff[kNumOutputs]) {
    for (int n = 0; n < kNumOutputs; ++n) live_[n] = eff[n];
  }
  // System › Modulation after modulation (main loop): the tempo on the main screen, the
  // titles of the Mod pages and the range of a rotation.
  void SetLiveGlobal(const GlobalEff &g) { glob_ = g; }
  // External clock: the steady tempo (TempoMeter, twice a second). A change of one tenth
  // shows when it holds over two readings (1 s), more at once; the tenth only while the
  // source is even enough.
  void SetExtTempo(const TempoMeter::Result &r, uint32_t now_ms);
  // Clock check: the newest result for the Clock input (main loop, 10/s).
  void SetClockWatch(const ClockWatch::View &v) { watch_ = v; }
  // The first TR input with the role Clock (0–3), −1 = none: no clock check then.
  int ClockInput() const;
  bool clock_page() const { return screen_ == Screen::kMonitor && monitor_page_ == 1; }
  // A bar across the bottom of the main screen for 4 s.
  void Notice(const char *text, uint32_t now_ms);
  // Whether flash may be written now (presets wait otherwise).
  void SetFlashOk(bool ok) { flash_ok_ = ok; }

private:
  // ---- lists
  struct Row { uint8_t id; bool section; bool info; const char *label; };
  static constexpr int kMaxRows = 80;
  int BuildRows(Row *rows) const;          // visible rows of the current list
  void ValueText(int id, char *buf, int size) const;
  void ValueTextOf(const Settings &st, int id, char *buf, int size, bool with_pending) const;
  void Change(int id, int delta, uint32_t now_ms);
  void DrawList(Gfx &g, const rt::Snapshot &snap);
  void DrawPreview(Gfx &g);
  void DrawEuclid(Gfx &g, const OutputConfig &o);
  int euclid_step_ = -1;  // step played last by the selected output (from the snapshot)
  int8_t scale_cur_ = 0;   // System › Scales: the key chosen on the keyboard (0 = C)
  int step_cur_ = 0;        // Mode Step, Edit: the step under the frame (as drawn, Rotate included)
  int mute_pending_ = -1;   // output whose Mute switches when the right encoder is let go
  void MoveStepCursor(int dir);
  void MoveCursor(int delta);
  void CommitPending();       // settings that apply only when leaving their row
  // ---- choice overlay for rows with many or unordered values (Mode, TR roles, Division)
  static bool HasPopup(int id);
  int PopupCount(int id) const;
  int PopupPos(int id) const;
  const char *PopupLabel(int id, int pos) const;
  void DrawPopup(Gfx &g, int row_y);
  // ---- modulation: holding the right encoder on a row of the Output list opens its
  // connection page; on "Output" the trigger actions.
  int TargetOfRow(int id) const;            // OutputParam of an Output list row, or -1
  bool RowModulated(int id) const;
  void OpenMod(int row_id, uint32_t now_ms);
  void ChangeMod(int id, int delta, uint32_t now_ms);
  void ModValueText(const Settings &st, int id, char *buf, int size) const;
  int mod_target_ = -1;       // OutputParam of the page, -1 = trigger actions
  int mod_return_ = 0;        // Output list row to return to
  OutputConfig live_[kNumOutputs];
  bool IsList() const {
    return screen_ == Screen::kSystem || screen_ == Screen::kOutput || screen_ == Screen::kMod ||
           screen_ == Screen::kIntMod || screen_ == Screen::kGlobMod;
  }
  // ---- System › Modulators: a page per modulator, with its curve at the top
  bool HasPreview() const { return screen_ == Screen::kOutput || screen_ == Screen::kIntMod; }
  void OpenIntMod(int i);
  void DrawIntPreview(Gfx &g, const rt::Snapshot &snap);
  int int_sel_ = 0;           // modulator of the page (0–3)
  // ---- System › Modulation: a page per connection Mod 1–8
  void OpenGlobMod(int i);
  void GlobValueText(const Settings &st, int id, char *buf, int size) const;
  void ChangeGlob(int id, int delta);
  void GlobLiveText(char *buf, int size) const;  // what the connection gives now, for the title
  int glob_sel_ = 0;
  GlobalEff glob_;            // System › Modulation after the last pass
  // External tempo with its tenth: the value shown and since when the measured one has
  // differed from it.
  int shown_bpm10_ = 0;      // 0 = none (whole BPM from the fast filter)
  bool shown_tenths_ = false;
  int pending_bpm10_ = 0;     // a change of one tenth waiting for the next reading
  // ---- presets list
  // ---- System and Output lists: browse rows, edit one value at a time
  void HandleList(const Event &ev, uint32_t now_ms);
  void BeginEdit(int id);
  void AcceptEdit();
  void RevertEdit();
  void LeaveList();
  void OpenPresets();
  void KeepPresetVisible();
  void HandlePresets(const Event &ev, uint32_t now_ms);
  void DrawPresets(Gfx &g, uint32_t now_ms);
  void PresetNote(const char *text, uint32_t now_ms);
  // ---- name of a preset just saved (left: position, right: character)
  // Preset actions: holding the right encoder on a slot opens a small menu
  // (Save, Rename, Copy, Paste, Delete, as far as they apply to the slot).
  void OpenPresetMenu(int slot, uint32_t now_ms);
  void HandlePresetMenu(const Event &ev, uint32_t now_ms);
  void RunPresetAct(PresetAct a, bool confirmed, uint32_t now_ms);
  void DrawPresetMenu(Gfx &g);
  void DrawConfirm(Gfx &g);
  static void DrawMenuBox(Gfx &g, const char *const *items, int n, int sel);
  static void DrawQuestion(Gfx &g, const char *q, const char *line2, const char *line3, const char *verb);
  // Output › Actions: Copy to, Reset, and Undo of the last one
  static bool IsActionRow(int id);
  void StartAction(int id);
  void HandleAction(const Event &ev);
  void DrawAction(Gfx &g);
  void DrawScaleEdit(Gfx &g);
  void ActTargetName(uint8_t mask, char *buf, int size) const;
  enum class ActConfirm : uint8_t { kNone, kCopy, kReset };
  enum class ActUndo : uint8_t { kNone, kCopy, kReset };
  bool act_menu_ = false;          // the Copy to menu is open
  uint8_t act_targets_[4] = {};    // its entries: a bit per output
  int act_n_ = 0, act_sel_ = 0;
  ActConfirm act_confirm_ = ActConfirm::kNone;
  ActUndo act_undo_ = ActUndo::kNone;  // what "Undo" brings back, while the list is open
  OutputConfig act_before_[kNumOutputs];
  void OpenName(int slot, uint32_t now_ms);
  void HandleName(const Event &ev, uint32_t now_ms);
  void CommitName(bool save, uint32_t now_ms);
  void UniqueName(const char *name, int slot, char *out, int size) const;
  void DrawName(Gfx &g);
  // ---- tap tempo (hold the left button, then tap it)
  void OpenTap(uint32_t now_ms);
  void FinishTap(int bpm);
  // ---- main screen
  void DrawTempo(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms);
  void DrawMonitor(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms);
  void DrawClockCheck(Gfx &g, const rt::Snapshot &snap);
  void DrawScreen(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms);
  void DrawOutputs(Gfx &g, const rt::Snapshot &snap, uint32_t now_ms);
  void Info(const char *text, uint32_t now_ms);
  void OutputInfo(int n, char *buf, int size) const;
  bool NoClockOutputs() const;
  void MarkChanged() { changed_ = true; }

  Settings *s_ = nullptr;
  PresetStore *presets_ = nullptr;
  int preset_cursor_ = 1, preset_first_ = 0;  // chosen slot (1–56), top row (0 = title)
  int loaded_slot_ = 0;          // preset loaded or saved last, 0 = none
  Settings loaded_;              // its content (pencil when the settings differ)
  char note_[16] = "";           // short message over the Presets list
  bool flash_ok_ = true;
  char banner_[32] = "";         // preset just loaded, bar across the bottom of the main screen
  uint32_t banner_until_ = 0;
  int rot_first_ = 0, rot_last_ = kNumOutputs - 1, rot_times_ = 0;  // rotation in force
  void RotateCopies(int times);
  mutable bool rows_full_ = false;
  bool bpm_turned_ = false;        // the left encoder turned the tempo while held
  uint32_t bpm_release_ms_ = 0;    // … and was let go then (Push&Turn regrip window)
  void ShowLoaded(int slot, uint32_t now_ms);
  uint32_t note_until_ = 0;
  char name_[kPresetNameLen + 1] = {};  // name being edited
  char name_auto_[kPresetNameLen + 1] = {};
  Settings name_settings_;       // settings when the editor opened; stored on "save"
  int name_slot_ = 0, name_item_ = kNameDelete;  // item: what the wheel shows
  bool name_rename_ = false;     // the editor renames only (the content stays)
  PresetAct menu_items_[7] = {};
  int menu_n_ = 0, menu_sel_ = 0;  // 0 items = no menu open
  bool menu_flip_ = false;         // opened on its top entry: right turns go down
  PresetAct confirm_ = PresetAct::kNone;  // question open for this action
  bool clip_valid_ = false;      // something was copied (kept until power-off)
  Settings clip_;
  char clip_name_[kPresetNameLen + 1] = {};
  int clip_slot_ = 0;            // slot the copy came from while it still holds it (icon), 0 = none
  int move_src_ = 0;             // Move/Swap: the slot being moved, 0 = not moving
  bool preset_flip_ = false;     // the list (or Move/Swap) opened on 01: right turns go down
  Screen screen_ = Screen::kMain;
  int sel_ = 0;                  // selected output
  int cursor_ = 1, first_ = 0;   // list cursor (index into visible rows) and scroll
  int about_scroll_ = 0;         // extra lines scrolled below the last row (About)
  uint32_t last_input_ms_ = 0;
  char info_[24] = "";
  uint32_t info_until_ = 0;
  uint8_t combo_lock_ = 0;       // controls whose events are ignored until released
  uint8_t ignore_release_ = 0;   // a long press is followed by a release: ignore it
  bool editing_ = false;          // a value in a list is being edited (inverted)
  int edit_id_ = -1, edit_sel_ = 0;
  Settings edit_before_;         // the settings when editing began (left press goes back)
  bool play_down_ = false;        // Play is down and has not acted yet
  uint32_t play_down_ms_ = 0;
  uint8_t swallow_ = 0;          // the next click of these controls does nothing (tap tempo)
  // Tap tempo screen.
  uint32_t taps_[4] = {};
  int ntaps_ = 0;
  // Short pulses stay visible on the display for at least 50 ms.
  uint32_t lit_until_[kNumOutputs] = {};
  uint32_t seen_rises_[kNumOutputs] = {};
  bool changed_ = false, setup_changed_ = false;
  int8_t pending_enc_ = -1;   // Encoder setting being chosen, -1 = none
  int8_t pending_src_ = -1;   // Source being chosen (0 Int, 1 Ext), -1 = none: applies on confirm
  int8_t pending_fn_ = -1;    // Function being chosen, -1 = none: applies on confirm
  int8_t fn_ask_ = -1;        // "Do you want to switch now?" is open for this function
  int8_t fn_request_ = -1;    // confirmed: main.cpp switches
  bool save_first_ = false;   // Source Ext confirmed: save the settings before it applies
  Settings before_;           // settings when the list was opened (pencil marks, undo)
  uint32_t tap_flash_until_ = 0;  // "TAP" lights up for each tap from a TR input
  int popup_ = -1;            // row id whose choice overlay is open, -1 = none
  bool popup_flip_ = false;   // it opened on its top entry: right turns go down
  int monitor_page_ = 0;       // 0 = inputs and outputs, 1 = clock check
  ClockWatch::View watch_;
  bool monitor_next_ = false; // System › Monitor On: show the monitor when the list is left
  int16_t lit_mv_[kNumOutputs] = {};  // monitor: voltage of the last high, kept with short pulses
};

}  // namespace tt
