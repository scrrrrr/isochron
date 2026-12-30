// isochron – tap tempo, the Presets list and menu, Output › Actions, questions and the name editor
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Part of ui.cpp: included at its end, in this order, and not compiled on its own.

// ------------------------------------------------------------------ tap tempo

void Ui::OpenTap(uint32_t now_ms) {
  if (IsList()) LeaveList();  // keeps an edited value
  if (screen_ == Screen::kPresetName) CommitName(false, now_ms);  // leaves without saving
  popup_ = -1;
  screen_ = Screen::kMain;
  if (s_->clock.source == ClockSource::kExt) {
    Info("Ext clock", now_ms);
    return;
  }
  screen_ = Screen::kTap;
  fn_ask_ = -1;
  ntaps_ = 0;
}

void Ui::FinishTap(int bpm) {
  if (bpm) {
    s_->clock.bpm = (uint16_t)bpm;
    MarkChanged();
  }
  screen_ = Screen::kMain;
}

// ------------------------------------------------------------------ presets

namespace {
constexpr int kPresetRows = 4;      // 16 px each, the whole screen
// The list scrolls as rows 0–57: row 0 is the title "Select Preset", rows 1–32
// are presets 01–32, row 33 is the section "Included Presets", rows 34–49 are
// presets 33–56. The title scrolls out with the list; the cursor skips the section.
constexpr int kPresetSectionRow = kUserPresetSlots + 1;
constexpr int kPresetListRows = kPresetSlots + 2;
int PresetRow(int slot) { return slot < kPresetSectionRow ? slot : slot + 1; }
int RowSlot(int row) { return row < kPresetSectionRow ? row : row - 1; }
constexpr int kPresetMaxFirst = kPresetListRows - kPresetRows;
constexpr int kPresetRowH = 16;
constexpr int kPresetNumX = 3;
constexpr int kPresetMarkX = 114;   // dot or pencil after the name
}  // namespace

void Ui::KeepPresetVisible() {
  const int row = PresetRow(preset_cursor_);
  if (row < preset_first_) preset_first_ = row;
  if (row >= preset_first_ + kPresetRows) preset_first_ = row - kPresetRows + 1;
  if (preset_cursor_ == 1) preset_first_ = 0;
}

void Ui::OpenPresets() {
  screen_ = Screen::kPresets;
  move_src_ = 0;
  menu_n_ = 0;
  confirm_ = PresetAct::kNone;
  preset_cursor_ = loaded_slot_ ? loaded_slot_ : 1;
  preset_flip_ = true;
  preset_first_ = PresetRow(preset_cursor_) - 1;
  if (preset_first_ > kPresetMaxFirst) preset_first_ = kPresetMaxFirst;
  if (preset_first_ < 0) preset_first_ = 0;
  note_until_ = 0;
}

void Ui::Rotate(int times) {
  if (!rot_times_) {
    const int a = glob_.active & (1u << (int)GlobalParam::kRotateFirst) ? glob_.rotate_first : s_->rotate_first;
    const int b = glob_.active & (1u << (int)GlobalParam::kRotateLast) ? glob_.rotate_last : s_->rotate_last;
    rot_first_ = a < b ? a : b;
    rot_last_ = a < b ? b : a;
  }
  RotateOutputs(s_->out, rot_first_, rot_last_, times);
  RotateCopies(times);
  const int span = rot_last_ - rot_first_ + 1;
  rot_times_ = span > 1 ? ((rot_times_ + times) % span + span) % span : 0;
  changed_ = true;
}

// The copies kept for going back (a value being edited, the list entered,
// the last Output action) turn with the outputs, so cancelling an edit during a
// rotation does not undo the rotation behind its back.
void Ui::RotateCopies(int times) {
  if (editing_) RotateOutputs(edit_before_.out, rot_first_, rot_last_, times);
  RotateOutputs(before_.out, rot_first_, rot_last_, times);
  if (act_undo_ != ActUndo::kNone) RotateOutputs(act_before_, rot_first_, rot_last_, times);
}

bool Ui::Unrotate() {
  if (!rot_times_) return false;
  RotateOutputs(s_->out, rot_first_, rot_last_, -rot_times_);
  RotateCopies(-rot_times_);
  rot_times_ = 0;
  changed_ = true;
  return true;
}

Settings Ui::Current() const {
  Settings c = *s_;
  if (rot_times_) RotateOutputs(c.out, rot_first_, rot_last_, -rot_times_);
  return c;
}

void Ui::SetExtTempo(const TempoMeter::Result &r, uint32_t now_ms) {
  (void)now_ms;
  if (!r.valid) {
    shown_bpm10_ = 0;
    pending_bpm10_ = 0;
    return;
  }
  shown_tenths_ = r.tenths;
  const int d = r.bpm10 - shown_bpm10_;
  if (shown_bpm10_ <= 0 || d >= 2 || d <= -2) {
    shown_bpm10_ = r.bpm10;
    pending_bpm10_ = 0;
  } else if (d != 0) {
    if (pending_bpm10_ == r.bpm10) {
      shown_bpm10_ = r.bpm10;
      pending_bpm10_ = 0;
    } else {
      pending_bpm10_ = r.bpm10;
    }
  } else {
    pending_bpm10_ = 0;
  }
}

void Ui::RestoreLoaded(int slot, uint32_t now_ms) {
  if (slot < 1 || !presets_ || !presets_->Has(slot) || !presets_->Load(slot, loaded_)) return;
  loaded_slot_ = slot;
  if (now_ms && SamePreset(Current(), loaded_)) {
    snprintf(banner_, sizeof(banner_), "%02d %s", slot, presets_->Name(slot));
    banner_until_ = now_ms + 2000;
  }
}

void Ui::ShowLoaded(int slot, uint32_t now_ms) {
  loaded_slot_ = slot;
  loaded_ = *s_;
  rot_times_ = 0;
  char buf[24];
  snprintf(buf, sizeof(buf), "%02d %s", slot, presets_->Name(slot));
  // The loaded preset as a light bar across the whole width, so a long name fits.
  snprintf(banner_, sizeof(banner_), "%s", buf);
  banner_until_ = now_ms + kInfoMs;
  info_until_ = now_ms;
}

void Ui::Notice(const char *text, uint32_t now_ms) {
  snprintf(banner_, sizeof(banner_), "%s", text);
  banner_until_ = now_ms + 4000;
}

void Ui::StoreError(const char *what, uint32_t now_ms) {
  PresetNote("Not stored", now_ms);
  snprintf(banner_, sizeof(banner_), "Not stored: %s", what);
  banner_until_ = now_ms + 4000;
}

void Ui::PresetNote(const char *text, uint32_t now_ms) {
  strncpy(note_, text, sizeof(note_) - 1);
  note_[sizeof(note_) - 1] = 0;
  note_until_ = now_ms + kNoteMs;
}

// Left encoder: turn = choose, click = back. Right encoder: click = load and back
// to the main screen, hold = save the current settings here (01–32). The Presets
// list works like a choice list: the right encoder chooses (clockwise = the next
// preset, down), the left encoder only goes back: press = back to the main screen,
// and holding it anywhere in the list, its menu or a question also goes back to
// the main screen.
void Ui::HandlePresets(const Event &ev, uint32_t now_ms) {
  const int slot = preset_cursor_;
  const int step = ev.type == EvType::kTurn ? (preset_flip_ ? ev.delta : -ev.delta) : 0;
  if (ev.type == EvType::kLongPress && ev.ctl == Ctl::kEncL) {
    ignore_release_ |= 1u << (int)ev.ctl;
    move_src_ = 0;
    screen_ = Screen::kMain;
    return;
  }
  if (move_src_) {
    // Move/Swap: either encoder turns to the target (01–32), right press = move there
    // (or swap with the preset there), left press = cancel. Holding does nothing.
    if (ev.type == EvType::kTurn) {
      preset_cursor_ = Step(preset_cursor_, step, 1, kUserPresetSlots);
      KeepPresetVisible();
    } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
      preset_cursor_ = move_src_;
      move_src_ = 0;
      KeepPresetVisible();
    } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
      if (slot == move_src_ || PresetStore::IsFactory(slot)) return;
      const bool swap = presets_->Has(slot);
      presets_->Swap(move_src_, slot, flash_ok_);
      auto follow = [&](int &s) {  // markers travel with their preset
        if (s == move_src_) s = slot;
        else if (s == slot) s = move_src_;
      };
      follow(loaded_slot_);
      follow(clip_slot_);
      move_src_ = 0;
      PresetNote(swap ? "Swapped" : "Moved", now_ms);
    } else if (ev.type == EvType::kLongPress) {
      ignore_release_ |= 1u << (int)ev.ctl;
    }
    return;
  }
  // Both encoders move through the list: it is a list like the others, where the left
  // encoder chooses the row, and live the right hand alone can still choose and load.
  if (ev.type == EvType::kTurn) {
    preset_cursor_ = Step(preset_cursor_, step, 1, kPresetSlots);
    KeepPresetVisible();
    note_until_ = 0;
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
    screen_ = Screen::kMain;
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
    if (!presets_ || !presets_->Load(slot, *s_)) return;  // empty slot: nothing happens
    ShowLoaded(slot, now_ms);
    MarkChanged();
    screen_ = Screen::kMain;
  } else if (ev.type == EvType::kLongPress && ev.ctl == Ctl::kEncR) {
    ignore_release_ |= 1u << (int)ev.ctl;
    if (presets_) OpenPresetMenu(slot, now_ms);  // Save, Rename, Copy, Paste, Delete
  }
}

namespace {
// Copy symbol (two pages, 7 x 9, bit 0 = left column): on the row of the preset
// the current copy came from.
constexpr uint8_t kCopyIcon[9] = {0x7C, 0x44, 0x5F, 0x51, 0x51, 0x51, 0x71, 0x11, 0x1F};
constexpr int kCopyIconRight = 111;
// Move/Swap: the preset being moved shows a triangle up over a triangle down
// (7 x 9, same place as the copy symbol, which it covers while moving; draft M2).
constexpr uint8_t kMoveIcon[9] = {0x08, 0x1C, 0x3E, 0x7F, 0x00, 0x7F, 0x3E, 0x1C, 0x08};
}  // namespace

void Ui::DrawPresets(Gfx &g, uint32_t now_ms) {
  for (int i = 0; i < kPresetRows; ++i) {
    const int row = preset_first_ + i;
    if (row >= kPresetListRows) break;
    const int slot = RowSlot(row);
    const int y = i * kPresetRowH;
    if (row == kPresetSectionRow) {
      // Section row between your presets and the included ones, drawn exactly as
      // the sections of the System list.
      const char *label = "Included Presets";
      const int w = Gfx::TextWidth(label);
      const int x = (122 - w) / 2;
      const int ty = y + 5;
      g.HLine(2, ty + 3, x - 4, true);
      g.HLine(x + w + 3, ty + 3, 120 - (x + w + 3), true);
      g.Text(x, ty, label);
      continue;
    }
    if (slot == 0) {
      // Title in the list font, aligned with the numbers; a line under it up to
      // the scroll bar.
      if (move_src_) {
        char t[24];
        snprintf(t, sizeof(t), "Move %02d to", move_src_);
        g.Text10(kPresetNumX, y + 1, t);
      } else {
        g.Text10(kPresetNumX, y + 1, "Select Preset");
      }
      g.HLine(0, y + kPresetRowH - 2, 124);
      continue;
    }
    const bool cur = slot == preset_cursor_;
    if (cur) g.Fill(0, y, 123, kPresetRowH);
    char num[12];
    snprintf(num, sizeof(num), "%02d", slot);
    g.Text10(kPresetNumX, y + 1, num, cur);
    // the name keeps the same gap after the number: further right only after three digits
    const int name_x = kPresetNumX + Gfx::TextWidth10(num) + 6;
    const bool has = presets_ && presets_->Has(slot);
    g.Text10(name_x, y + 1, has ? presets_->Name(slot) : "empty", cur);
    if (slot == move_src_) g.Frame(0, y, 123, kPresetRowH);  // the preset being moved
    if (slot == move_src_) {
      for (int r = 0; r < 9; ++r)
        for (int c = 0; c < 7; ++c)
          if (kMoveIcon[r] & (1u << c)) g.Pixel(kCopyIconRight - 6 + c, y + 4 + r, !cur);
    } else if (slot == clip_slot_) {
      for (int r = 0; r < 9; ++r)
        for (int c = 0; c < 7; ++c)
          if (kCopyIcon[r] & (1u << c)) g.Pixel(kCopyIconRight - 6 + c, y + 4 + r, !cur);
    }
    if (slot == loaded_slot_) {
      // Dot: this preset is loaded. Pencil: loaded, then changed.
      if (SamePreset(Current(), loaded_)) g.Disc(kPresetMarkX + 3, y + 8, 2, !cur);
      else g.Icon(kPresetMarkX, y + 5, font::Icon::kPencil, cur);
    }
  }
  // Scroll bar.
  g.VLine(kScrollX, 0, Gfx::kH, true);
  const int th = Gfx::kH * kPresetRows / kPresetListRows < 4 ? 4 : Gfx::kH * kPresetRows / kPresetListRows;
  const int ty = (Gfx::kH - th) * preset_first_ / kPresetMaxFirst;
  g.Fill(kScrollX - 1, ty, 3, th);
  // Message after a save attempt or an empty slot.
  if ((int32_t)(note_until_ - now_ms) > 0) {
    const int w = Gfx::TextWidth(note_) + 12;
    const int x = (123 - w) / 2;
    g.Fill(x, 22, w, 19, false);
    g.Frame(x, 22, w, 19);
    g.TextCentre(x, x + w, 28, note_);
  }
}

// ------------------------------------------------------------------ preset actions

// Which actions a slot offers: empty = Save (+ Paste after a Copy); factory =
// Copy; in use = Save, Rename, Copy, (Paste), Move/Swap, Delete. Save, Paste and
// Delete on a slot in use ask first; Move/Swap never loses a preset, so it does not.
void Ui::OpenPresetMenu(int slot, uint32_t now_ms) {
  (void)now_ms;
  const bool has = presets_->Has(slot);
  menu_n_ = 0;
  // Copy and Paste are left out on the slot the current copy came from.
  const bool source = slot == clip_slot_;
  if (PresetStore::IsFactory(slot)) {
    if (has && !source) menu_items_[menu_n_++] = PresetAct::kCopy;
  } else {
    if (presets_->Deleted(slot)) menu_items_[menu_n_++] = PresetAct::kUndo;  // first: why you came here
    menu_items_[menu_n_++] = PresetAct::kSave;
    if (has) menu_items_[menu_n_++] = PresetAct::kRename;
    if (has && !source) menu_items_[menu_n_++] = PresetAct::kCopy;
    if (clip_valid_ && !source) menu_items_[menu_n_++] = PresetAct::kPaste;
    if (has) menu_items_[menu_n_++] = PresetAct::kMove;
    if (has) menu_items_[menu_n_++] = PresetAct::kDelete;
  }
  if (!menu_n_) return;  // e.g. an empty included slot: nothing to do
  menu_sel_ = 0;
  menu_flip_ = true;
  confirm_ = PresetAct::kNone;
  note_until_ = 0;
}

// Menu: right turn = choose (clockwise = down, as in every list), right press = do
// it, left press = back to the list; left turn does nothing. Question: right press
// = yes, left press = no. Holding does nothing here.
void Ui::HandlePresetMenu(const Event &ev, uint32_t now_ms) {
  if (ev.type == EvType::kLongPress) {
    ignore_release_ |= 1u << (int)ev.ctl;
    if (ev.ctl == Ctl::kEncL) {  // back to the main screen; nothing is carried out
      menu_n_ = 0;
      confirm_ = PresetAct::kNone;
      screen_ = Screen::kMain;
    }
    return;
  }
  if (confirm_ != PresetAct::kNone) {
    if (ev.type != EvType::kPress) return;
    const PresetAct a = confirm_;
    confirm_ = PresetAct::kNone;
    if (ev.ctl == Ctl::kEncR) RunPresetAct(a, true, now_ms);
    return;
  }
  if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
    menu_sel_ = Step(menu_sel_, menu_flip_ ? Sign(ev.delta) : -Sign(ev.delta), 0, menu_n_ - 1);
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
    menu_n_ = 0;
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
    const PresetAct a = menu_items_[menu_sel_];
    menu_n_ = 0;
    RunPresetAct(a, false, now_ms);
  }
}

void Ui::RunPresetAct(PresetAct a, bool confirmed, uint32_t now_ms) {
  const int slot = preset_cursor_;
  const bool has = presets_->Has(slot);
  // Overwriting or removing a preset asks first.
  if (!confirmed && has && (a == PresetAct::kSave || a == PresetAct::kPaste || a == PresetAct::kDelete)) {
    confirm_ = a;
    return;
  }
  switch (a) {
    case PresetAct::kSave:
      OpenName(slot, now_ms);  // nothing is saved until "save" in the editor
      if (name_[0]) name_item_ = kNameSave;
      break;
    case PresetAct::kRename:
      OpenName(slot, now_ms);
      name_rename_ = true;
      break;
    case PresetAct::kCopy:
      DefaultSettings(clip_);
      presets_->Load(slot, clip_);
      snprintf(clip_name_, sizeof(clip_name_), "%s", presets_->Name(slot));
      clip_valid_ = true;
      clip_slot_ = slot;
      PresetNote("Copied", now_ms);
      break;
    case PresetAct::kPaste:
      if (!clip_valid_) break;
      {
        char name[kPresetNameLen + 1];
        UniqueName(clip_name_, slot, name, sizeof(name));
        presets_->Save(slot, clip_, name, flash_ok_);
      }
      if (slot == loaded_slot_) loaded_slot_ = 0;  // what is loaded no longer matches this slot
      if (slot == clip_slot_) clip_slot_ = 0;
      PresetNote("Pasted", now_ms);  // written at once, or at the next stop (see the manual)
      break;
    case PresetAct::kDelete:
      presets_->Delete(slot, flash_ok_);
      if (slot == loaded_slot_) loaded_slot_ = 0;
      if (slot == clip_slot_) clip_slot_ = 0;  // the copy itself stays and can still be pasted
      PresetNote("Deleted", now_ms);
      break;
    case PresetAct::kMove:
      move_src_ = slot;  // now choose where it goes (HandlePresets)
      preset_flip_ = true;
      break;
    case PresetAct::kUndo:
      presets_->Undelete(slot, flash_ok_);
      PresetNote("Restored", now_ms);
      break;
    case PresetAct::kNone:
      break;
  }
}

namespace {
const char *ActName(Ui::PresetAct a) {
  switch (a) {
    case Ui::PresetAct::kUndo: return "Undo Delete";
    case Ui::PresetAct::kSave: return "Save";
    case Ui::PresetAct::kRename: return "Rename";
    case Ui::PresetAct::kCopy: return "Copy";
    case Ui::PresetAct::kPaste: return "Paste";
    case Ui::PresetAct::kMove: return "Move/Swap";
    case Ui::PresetAct::kDelete: return "Delete";
    default: return "";
  }
}
}  // namespace

// ------------------------------------------------------------------ Output › Actions

bool Ui::IsActionRow(int id) { return id == kUndoAct || id == kCopyTo || id == kResetOut; }

void Ui::StartAction(int id) {
  if (id == kUndoAct) {
    if (act_undo_ == ActUndo::kNone) return;
    for (int n = 0; n < kNumOutputs; ++n) s_->out[n] = act_before_[n];
    act_undo_ = ActUndo::kNone;
    MoveCursor(0);
    MarkChanged();
    return;
  }
  if (id == kResetOut) {
    act_confirm_ = ActConfirm::kReset;
    return;
  }
  // Copy to: the other outputs, then all three (A, C and D on output B)
  act_n_ = 0;
  for (int n = 0; n < kNumOutputs; ++n)
    if (n != sel_) act_targets_[act_n_++] = (uint8_t)(1u << n);
  act_targets_[act_n_++] = (uint8_t)(((1u << kNumOutputs) - 1) & ~(1u << sel_));
  act_sel_ = 0;
  act_menu_ = true;
}

// Menu: right turn chooses (clockwise = down), right press asks, left press closes.
// Question: right press = yes, left press = no. Holding does nothing here.
void Ui::HandleAction(const Event &ev) {
  if (act_confirm_ != ActConfirm::kNone) {
    if (ev.type != EvType::kPress) return;
    const ActConfirm what = act_confirm_;
    act_confirm_ = ActConfirm::kNone;
    if (ev.ctl != Ctl::kEncR) return;
    act_menu_ = false;
    for (int n = 0; n < kNumOutputs; ++n) act_before_[n] = s_->out[n];
    if (what == ActConfirm::kReset) {
      OutputConfig def[kNumOutputs];
      DefaultOutputs(def);
      const bool mute = s_->out[sel_].mute;
      s_->out[sel_] = def[sel_];
      s_->out[sel_].mute = mute;
      act_undo_ = ActUndo::kReset;
    } else {
      const uint8_t mask = act_targets_[act_sel_];
      for (int n = 0; n < kNumOutputs; ++n) {
        if (!(mask >> n & 1u)) continue;
        const bool mute = s_->out[n].mute;
        s_->out[n] = s_->out[sel_];
        s_->out[n].mute = mute;
      }
      act_undo_ = ActUndo::kCopy;
    }
    MarkChanged();
    // the cursor goes to the new "Undo" row, the first of the section
    Row rows[kMaxRows];
    const int m = BuildRows(rows);
    for (int i = 0; i < m; ++i) if (rows[i].id == kUndoAct) cursor_ = i;
    MoveCursor(0);
    return;
  }
  if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
    act_sel_ = Step(act_sel_, Sign(ev.delta), 0, act_n_ - 1);
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
    act_confirm_ = ActConfirm::kCopy;
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
    act_menu_ = false;
  }
}

void Ui::ActTargetName(uint8_t mask, char *buf, int size) const {
  char l[kNumOutputs][2];
  int k = 0;
  for (int n = 0; n < kNumOutputs; ++n)
    if (mask >> n & 1u) { l[k][0] = OutputChar(n); l[k][1] = 0; ++k; }
  if (k == 1) snprintf(buf, size, "Output %s", l[0]);
  else if (k == 2) snprintf(buf, size, "%s and %s", l[0], l[1]);
  else snprintf(buf, size, "%s, %s and %s", l[0], l[1], l[2]);
}

void Ui::DrawAction(Gfx &g) {
  if (act_menu_) {
    char names[kNumOutputs][16];
    const char *p[kNumOutputs];
    for (int i = 0; i < act_n_; ++i) {
      ActTargetName(act_targets_[i], names[i], sizeof(names[i]));
      p[i] = names[i];
    }
    DrawMenuBox(g, p, act_n_, act_sel_);
  }
  if (act_confirm_ == ActConfirm::kNone) return;
  // Only the question; Reset names what the output becomes, its factory setting: A
  // Clock ×1, B ×2, C ×4, D Bar Trigger.
  char q[32];
  const char self[2] = {OutputChar(sel_), 0};
  if (act_confirm_ == ActConfirm::kReset) {
    OutputConfig def[kNumOutputs];
    DefaultOutputs(def);
    if (def[sel_].mode == OutputMode::kBarTrigger) snprintf(q, sizeof(q), "Reset %s to Bar Trigger?", self);
    else snprintf(q, sizeof(q), "Reset %s to Clock %s?", self, kDivisions[def[sel_].division].label);
  } else {
    char list[16];
    const uint8_t mask = act_targets_[act_sel_];
    ActTargetName(mask, list, sizeof(list));
    const bool one = (mask & (mask - 1)) == 0;
    snprintf(q, sizeof(q), "Copy %s to %s?", self, one ? list + 7 : list);
  }
  DrawQuestion(g, q, nullptr, nullptr, act_confirm_ == ActConfirm::kReset ? "Reset" : "Copy");
}

void Ui::DrawPresetMenu(Gfx &g) {
  const char *p[7];
  for (int i = 0; i < menu_n_; ++i) p[i] = ActName(menu_items_[i]);
  DrawMenuBox(g, p, menu_n_, menu_sel_);
}

// Like the choice lists: small font, the chosen entry on a light bar, a frame;
// vertically centred and against the right edge of the display.
void Ui::DrawMenuBox(Gfx &g, const char *const *items, int n, int sel) {
  int maxw = 0;
  for (int i = 0; i < n; ++i) {
    const int w = Gfx::TextWidth(items[i]);
    if (w > maxw) maxw = w;
  }
  const int pad = 4;
  const int w = maxw + 2 * pad + 2, h = n * kRowH + 4;
  const int x = Gfx::kW - w, y = (Gfx::kH - h) / 2;
  g.Fill(x - 1, y - 1, w + 1, h + 2, false);  // one dark pixel around the frame
  g.Frame(x, y, w, h);
  for (int i = 0; i < n; ++i) {
    const int ty = y + 3 + i * kRowH;
    const bool cur = i == sel;
    if (cur) g.Fill(x + 2, ty - 1, w - 4, kRowH);
    g.TextRight(x + w - 1 - pad, ty, items[i], cur);
  }
}

namespace {
// The question box: an empty encoder circle with a down arrow inside (press), 13 x
// 13, bit 0 = left column.
constexpr uint16_t kEncPress[13] = {0x01F0, 0x060C, 0x0C06, 0x0842, 0x1041, 0x1041, 0x1041,
                                    0x1151, 0x10E1, 0x0842, 0x0C06, 0x060C, 0x01F0};
void Bitmap13(Gfx &g, int x0, int y0, const uint16_t *rows);
}  // namespace

void Ui::DrawConfirm(Gfx &g) {
  // The question, then the whole name of the preset it is about, in quotes .
  // Delete adds that Undo brings it back, so its box is taller.
  const bool del = confirm_ == PresetAct::kDelete;
  char q[24];
  if (del) snprintf(q, sizeof(q), "Delete %02d?", preset_cursor_);
  else snprintf(q, sizeof(q), "Really %s %02d?", confirm_ == PresetAct::kPaste ? "replace" : "overwrite", preset_cursor_);
  char name[kPresetNameLen + 3];
  snprintf(name, sizeof(name), "\"%s\"", presets_ ? presets_->Name(preset_cursor_) : "");
  DrawQuestion(g, q, name, del ? "(Undo restores it)" : nullptr,
               del ? "Delete" : confirm_ == PresetAct::kPaste ? "Paste" : "Save");
}

// A question box: one to three lines, then "Cancel" (left encoder) and the verb of the
// action (right encoder), after the platform guidelines: a cancel button is "Cancel",
// the other names what happens, never yes/no or OK.
void Ui::DrawQuestion(Gfx &g, const char *q, const char *line2, const char *line3, const char *verb) {
  const bool tall = line3 != nullptr;
  const int x = 3, y = tall ? 1 : 9, w = 121, h = tall ? 62 : 46;
  g.Fill(x - 1, y - 1, w + 2, h + 2, false);
  g.Frame(x, y, w, h);
  g.TextCentre(x, x + w - 1, y + (tall ? 8 : line2 ? 5 : 10), q);
  if (line2) g.TextCentre(x, x + w - 1, y + (tall ? 18 : 15), line2);
  if (tall) g.TextCentre(x, x + w - 1, y + 28, line3);
  // Left encoder = no, right encoder = yes; the words are centred on the
  // circles. The circles stand above the real encoders: the right one 2 px left
  // of the centre of outputs B and D (x 111), the left one mirrored about the
  // middle of the display (x 63.5): centres x 109 and x 18.
  constexpr int kYesCx = 111 - 2;
  constexpr int kNoCx = 127 - kYesCx;
  const int ry = y + h - 3 - 13;
  Bitmap13(g, kNoCx - 6, ry, kEncPress);
  g.Text(kNoCx + 7 + 3, ry + 3, "Cancel");
  Bitmap13(g, kYesCx - 6, ry, kEncPress);
  g.TextRight(kYesCx - 7 - 3, ry + 3, verb);
}

// ------------------------------------------------------------------ preset name

void Ui::OpenName(int slot, uint32_t now_ms) {
  (void)now_ms;
  screen_ = Screen::kPresetName;
  name_slot_ = slot;
  name_rename_ = false;
  name_settings_ = Current();  // what "save" will store (never the rotation)
  // The automatic name: the loaded preset's name while it is unchanged (as "P:" shows
  // it), otherwise the tempo.
  const bool unchanged =
      loaded_slot_ && presets_ && presets_->Has(loaded_slot_) && SamePreset(Current(), loaded_);
  if (unchanged)
    snprintf(name_auto_, sizeof(name_auto_), "%s", presets_->Name(loaded_slot_));
  else
    AutoPresetName(*s_, name_auto_, sizeof(name_auto_));
  // A slot in use starts with its name, an empty one with the unchanged preset's name;
  // otherwise the editor starts empty and offers the automatic name in the wheel.
  name_[0] = 0;
  if (presets_ && presets_->Has(slot)) snprintf(name_, sizeof(name_), "%s", presets_->Name(slot));
  else if (unchanged) snprintf(name_, sizeof(name_), "%s", name_auto_);
  name_item_ = name_[0] ? kNameDelete : kNameAuto;
}

// 'name' if no other user preset (01–32, apart from 'slot') has it; otherwise with a number,
// "Verse2", "Verse3" … up to 99. If it no longer fits in 12 characters, the number takes the place
// of the last ones. An included preset's name is allowed: they are kept apart, as over the editor
// link.
void Ui::UniqueName(const char *name, int slot, char *out, int size) const {
  auto taken = [&](const char *n) {
    if (!presets_) return false;
    for (int s = 1; s <= kUserPresetSlots; ++s)
      if (s != slot && presets_->Has(s) && strcmp(presets_->Name(s), n) == 0) return true;
    return false;
  };
  snprintf(out, size, "%s", name);
  if (!taken(out)) return;
  int stem = (int)strlen(name);
  while (stem > 0 && name[stem - 1] >= '0' && name[stem - 1] <= '9') --stem;
  if (stem == 0) stem = (int)strlen(name);
  for (int k = 2; k <= 99; ++k) {
    char num[4];
    snprintf(num, sizeof(num), "%d", k);
    int keep = stem;
    const int room = kPresetNameLen - (int)strlen(num);
    if (keep > room) {
      keep = room;
      while (keep > 0 && name[keep - 1] == ' ') --keep;
    }
    snprintf(out, size, "%.*s%s", keep, name, num);
    if (!taken(out)) return;
  }
}

// The name editor: the cursor is always at the end of the name. The right encoder turns a
// wheel: Save and Delete, then the characters. An empty name has the automatic name in
// place of Save and Delete; a full one only Save and Delete, with no wrap. A right click
// does what the wheel shows (save, delete the last character, add the character, or put
// in the automatic name) and the wheel stays where it is, so clicking again deletes or
// adds once more. Left click: cancel. Turning the left encoder does nothing; holding does
// nothing, as in every list.
namespace {
int NameWheelSize(int len) {
  return len >= kPresetNameLen ? 2 : len == 0 ? 1 + kNumNameChars : 2 + kNumNameChars;
}
int NameWheelItem(int len, int i) {  // the item at place i of the wheel
  if (len == 0) return i == 0 ? Ui::kNameAuto : Ui::kNameChar0 + i - 1;
  return i < 2 ? i : Ui::kNameChar0 + i - 2;
}
int NameWheelPlace(int len, int item) {
  if (len == 0) return item == Ui::kNameAuto ? 0 : item - Ui::kNameChar0 + 1;
  return item < 2 ? item : item - Ui::kNameChar0 + 2;
}
}  // namespace

void Ui::HandleName(const Event &ev, uint32_t now_ms) {
  const int len = (int)strlen(name_);
  if (ev.type == EvType::kTurn && ev.ctl == Ctl::kEncR) {
    const int n = NameWheelSize(len), i = NameWheelPlace(len, name_item_) + ev.delta;
    name_item_ = NameWheelItem(len, len >= kPresetNameLen ? Step(i, 0, 0, n - 1)  // full: no wrap
                                                          : (i % n + n) % n);
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncR) {
    if (name_item_ == kNameSave) {
      CommitName(true, now_ms);
    } else if (name_item_ == kNameDelete) {
      if (len > 0) name_[len - 1] = 0;  // (Delete is offered only with a character to delete)
      if (len <= 1) name_item_ = kNameAuto;  // empty: the automatic name takes its place
    } else if (name_item_ == kNameAuto) {
      snprintf(name_, sizeof(name_), "%s", name_auto_);
      name_item_ = kNameSave;  // a second click saves, as before
    } else {
      name_[len] = kNameChars[name_item_ - kNameChar0];
      name_[len + 1] = 0;
      if (len + 1 >= kPresetNameLen) name_item_ = kNameDelete;  // full: the wheel cannot stay
    }
  } else if (ev.type == EvType::kPress && ev.ctl == Ctl::kEncL) {
    CommitName(false, now_ms);
  } else if (ev.type == EvType::kLongPress) {
    ignore_release_ |= 1u << (int)ev.ctl;  // holding does nothing; its release neither
  }
}

// save: store the settings from when the editor opened under the edited name
// (an empty name falls back to the automatic one). Otherwise nothing is
// stored. Both return to the Presets list.
void Ui::CommitName(bool save, uint32_t now_ms) {
  char name[kPresetNameLen + 1];
  int start = 0, end = (int)strlen(name_);
  while (start < end && name_[start] == ' ') ++start;  // no leading or trailing spaces
  while (end > start && name_[end - 1] == ' ') --end;
  memcpy(name, name_ + start, end - start);
  name[end - start] = 0;
  if (save && presets_) {
    // An empty name, or one another preset already has, is not saved at once: the
    // editor shows the automatic name, or the name with a number ("Verse2"), and
    // a second press saves it.
    char unique[kPresetNameLen + 1];
    UniqueName(name[0] ? name : name_auto_, name_slot_, unique, sizeof(unique));
    if (!name[0] || strcmp(unique, name) != 0) {
      snprintf(name_, sizeof(name_), "%s", unique);  // the wheel stays on Save
      return;
    }
  }
  screen_ = Screen::kPresets;
  preset_cursor_ = name_slot_;
  KeepPresetVisible();
  if (!save || !presets_) return;
  // Flash is written only while the clock is not running (R1); otherwise the
  // preset is kept and written at the next stop or pause.
  if (name_rename_) {  // Rename: only the name changes
    presets_->Rename(name_slot_, name, flash_ok_);
    PresetNote("Renamed", now_ms);
    return;
  }
  presets_->Save(name_slot_, name_settings_, name, flash_ok_);
  if (name_slot_ == clip_slot_) clip_slot_ = 0;  // no longer what was copied
  loaded_slot_ = name_slot_;
  loaded_ = name_settings_;
  PresetNote("Saved", now_ms);
}

namespace {
// What the right encoder does in the name editor: turn up and down. 13 x 13, bit 0 = left
// column. The left encoder only clicks (kEncPress).
constexpr uint16_t kEncUpDown[13] = {0x01F0, 0x060C, 0x0C46, 0x08E2, 0x11F1, 0x1041, 0x1041,
                                     0x1041, 0x11F1, 0x08E2, 0x0C46, 0x060C, 0x01F0};
void Bitmap13(Gfx &g, int x0, int y0, const uint16_t *rows) {
  for (int y = 0; y < 13; ++y)
    for (int x = 0; x < 13; ++x)
      if (rows[y] & (1u << x)) g.Pixel(x0 + x, y0 + y);
}

// The signs of the name editor's wheel, 11 x 9, bit 0 = left column, drawn 2 px below the
// top of a character of the large font. Delete: a key pointing left with a 5 x 5 cross;
// Save: a box with a tick.
constexpr uint16_t kDelSign[9] = {0x7F8, 0x404, 0x512, 0x4A1, 0x441, 0x4A1, 0x512, 0x404, 0x7F8};
constexpr uint16_t kSaveSign[9] = {0x7FF, 0x401, 0x501, 0x481, 0x445, 0x429, 0x411, 0x401, 0x7FF};
constexpr int kSignW = 11;
void Sign11(Gfx &g, const uint16_t *rows, int x0, int y0, bool on) {
  for (int y = 0; y < 9; ++y)
    for (int x = 0; x < kSignW; ++x)
      if (rows[y] & (1u << x)) g.Pixel(x0 + x, y0 + 2 + y, on);
}
}  // namespace

void Ui::DrawName(Gfx &g) {
  // Button bar at the bottom: the left encoder bottom left (click = cancel), the right one
  // bottom right (turn = wheel, click = what the wheel shows), one pixel from the edges.
  constexpr int kBarY = Gfx::kH - 1 - 13;
  Bitmap13(g, 1, kBarY, kEncPress);
  Bitmap13(g, Gfx::kW - 2 - 12, kBarY, kEncUpDown);
  g.Text(17, kBarY + 3, "Cancel");  // as in a question: the click sign, no arrow
  g.TextRight(111, kBarY + 3, name_item_ == kNameSave     ? "\u2193Save"
                              : name_item_ == kNameDelete ? "\u2193Delete"
                                                          : "\u2193Add");
  // The name above the bar, the wheel at its end; the neighbours 17 px above and below.
  constexpr int kNameY = 17;
  char num[12];
  snprintf(num, sizeof(num), "%02d", name_slot_);
  g.Text10(kPresetNumX, kNameY, num);
  int x = kPresetNumX + Gfx::TextWidth10(num) + 6;
  g.Text10(x, kNameY, name_);
  if (name_[0]) x += Gfx::TextWidth10(name_) + 1;
  // One item of the wheel at x, y; a space as '_' where asked.
  auto width = [&](int it, bool mark) {
    if (it == kNameAuto) return Gfx::TextWidth10(name_auto_);
    if (it < kNameChar0) return kSignW;
    const char c = kNameChars[it - kNameChar0];
    const char t[2] = {c == ' ' && mark ? '_' : c, 0};
    return Gfx::TextWidth10(t);
  };
  auto put = [&](int x0, int y, int it, bool inv, bool mark) {
    if (it == kNameAuto) { g.Text10(x0, y, name_auto_, inv); return; }
    if (it < kNameChar0) { Sign11(g, it == kNameSave ? kSaveSign : kDelSign, x0, y, !inv); return; }
    const char c = kNameChars[it - kNameChar0];
    const char t[2] = {c == ' ' && mark ? '_' : c, 0};
    g.Text10(x0, y, t, inv);
  };
  const int bw = (width(name_item_, false) < 5 ? 5 : width(name_item_, false)) + 2;
  g.Fill(x - 1, kNameY - 1, bw, 17);
  put(x, kNameY, name_item_, true, false);
  // The neighbours: turning right brings the lower one in. A full name has only Save
  // above Delete, with no wrap. The automatic name stands left-aligned with the cursor.
  const int len = (int)strlen(name_), n = NameWheelSize(len), i = NameWheelPlace(len, name_item_);
  const bool full = len >= kPresetNameLen;
  const int up = full && i == 0 ? -1 : NameWheelItem(len, (i + n - 1) % n);
  const int down = full && i == n - 1 ? -1 : NameWheelItem(len, (i + 1) % n);
  auto near = [&](int it, int y) {
    put(it == kNameAuto ? x : x - 1 + (bw - width(it, true)) / 2, y, it, false, true);
  };
  if (up >= 0) near(up, kNameY - 17);
  if (down >= 0) near(down, kNameY + 17);
}
