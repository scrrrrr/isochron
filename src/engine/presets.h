// isochron – presets 01–56: 01–32 your own, 33–56 from the factory
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// A preset holds everything except the calibration and the Setup preferences:
// the clock, the four outputs, the input roles and Start Mode. The store keeps
// all presets in memory; a backend (flash on the Teensy, RAM in the host tests)
// keeps your own across power-off. Writing never happens while the clock runs
// (R1): a save while running waits and is written at the next stop or pause.
#pragma once
#include <stdint.h>
#include "engine/settings.h"
#include "engine/divisions.h"

namespace tt {

// Test presets: only in the diagnosis build or a test build, after the included presets (57 and up), so a
// hardware test loads exactly the same settings every time.
static constexpr int kTestPresetSlots = 0;
// The last included slot: the USB link lists and sends presets up to here, never test presets.
static constexpr int kLastFactorySlot = 56;
static constexpr int kPresetSlots = kLastFactorySlot + kTestPresetSlots;
static constexpr int kUserPresetSlots = 32;   // 01–32; 33–56 come from the factory
static constexpr int kPresetNameLen = 12;
static constexpr uint32_t kPresetMagic = 0x544B5031;  // 'TKP1'

struct PresetRecord {
  uint32_t magic = 0;
  char name[kPresetNameLen + 1] = {};
  uint8_t used = 0;          // 0 empty, 1 in use, 2 deleted (kept for "Undo Delete")
  uint16_t reserved0 = 0;
  Settings s;
  uint16_t check = 0;
  uint16_t reserved1 = 0;
};
static_assert(sizeof(PresetRecord) == 4 + kPresetNameLen + 1 + 1 + 2 + sizeof(Settings) + 2 + 2,
              "PresetRecord has padding: add an explicit reserved field");

class PresetBackend {
public:
  virtual ~PresetBackend() {}
  virtual bool Read(int slot, PresetRecord &r) = 0;          // slot 1–32
  virtual bool Write(int slot, const PresetRecord &r) = 0;
  // Writes the slots whose bit is set in 'mask' (bit n-1 = slot n) from user[];
  // a backend that keeps all presets in one file does that in one go.
  virtual bool WriteMany(const PresetRecord *user, uint64_t mask) {
    bool ok = true;
    for (int i = 0; i < 64; ++i)
      if (mask & (1ull << i)) ok = Write(i + 1, user[i]) && ok;
    return ok;
  }
};

class PresetStore {
public:
  void Begin(PresetBackend *backend);   // reads your presets into memory
  // Presets 01–32 in RAM; a backend that keeps them as one list uses these, not a copy.
  PresetRecord *records() { return user_; }
  static bool IsFactory(int slot) { return slot > kUserPresetSlots; }
  bool Has(int slot) const;
  const char *Name(int slot) const;     // "" for an empty slot
  // Copies the preset part (clock, outputs, roles, Start Mode) into 'target';
  // the Setup preferences of 'target' stay as they are.
  bool Load(int slot, Settings &target) const;
  // Saves the preset part of 's' to slot 1–32 under 'name'. Written at once if
  // may_write, otherwise kept and written by Flush() later. False for 33–56.
  bool Save(int slot, const Settings &s, const char *name, bool may_write);
  // Gives preset 1–32 a new name (written like Save). False for an empty slot.
  bool Rename(int slot, const char *name, bool may_write);
  // Exchanges presets a and b (1–32); either may be empty (= a move). Written like Save.
  bool Swap(int a, int b, bool may_write);
  // Deletes preset 1–32: the slot then counts as empty, but the preset is kept
  // (also in flash) until something else is stored there, so Undelete can bring
  // it back. False for 33–56 or an empty slot.
  bool Delete(int slot, bool may_write);
  bool Deleted(int slot) const;          // a deleted preset waits here for Undo
  bool Undelete(int slot, bool may_write);
  // Web editor: empty a slot for good (no Undo), and replace presets 01–32 at once
  // with 'recs' (kUserPresetSlots records).
  bool Erase(int slot, bool may_write);
  void ReplaceAll(const PresetRecord *recs, bool may_write);
  bool Pending() const { return pending_ != 0; }
  void Flush();                         // writes what waits (call while stopped)
  // Number of writes that failed since the last call (for a message on screen).
  int TakeWriteErrors() { const int n = write_errors_; write_errors_ = 0; return n; }

private:
  PresetRecord user_[kUserPresetSlots];
  uint64_t pending_ = 0;                // bit n-1: slot n waits to be written
  PresetBackend *backend_ = nullptr;
  int write_errors_ = 0;
};

// The preset part of two settings is the same (for the pencil after the name).
bool SamePreset(const Settings &a, const Settings &b);
// A name for a new preset from its content, e.g. "120 BPM" or "Ext clock".
void AutoPresetName(const Settings &s, char *buf, int size);
// The characters a name can use, in the order the right encoder steps through them.
extern const char kNameChars[];
extern const int kNumNameChars;
// Sets magic and check of a record whose name, 'used' and settings are filled in.
void SealRecord(PresetRecord &r);
// Magic, 'used' (1 or 2) and check are right.
bool RecordValid(const PresetRecord &r);
// Included presets (slots 33–56); false for an included slot that is still empty.
bool FactoryPreset(int slot, PresetRecord &r);

}  // namespace tt
