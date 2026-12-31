// isochron – your presets 01–32 in the Teensy's program flash
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// LittleFS on a reserved area at the end of the program flash: 256 KB in eight
// blocks of 32 KB. All presets are one JSON file there (see
// engine/preset_files.h). Writing to flash stops the processor for a moment, so the caller
// only writes while the clock is stopped (R1).
#pragma once
#include "engine/preset_files.h"

namespace tt {

class PresetFlash : public PresetBackend {
public:
  explicit PresetFlash(PresetRecord *records);  // records: PresetStore::records()
  bool Begin();  // false if the flash area could not be used (presets then live until power-off)
  bool Read(int slot, PresetRecord &r) override { return ok_ && files_.Read(slot, r); }
  bool Write(int slot, const PresetRecord &r) override { return ok_ && files_.Write(slot, r); }
  bool WriteMany(const PresetRecord *user, uint64_t mask) override { return ok_ && files_.WriteMany(user, mask); }
  bool ok() const { return ok_; }  // false: the flash area could not be used
  const char *LastError() const { return files_.LastError(); }
  // For System › About: blocks in use, e.g. "3/8", or what is wrong ("no flash").
  const char *Status();
  int removed() const { return removed_; }   // other files removed at start-up
  bool damaged() const { return files_.damaged(); }
  uint32_t unreadable() const { return files_.unreadable(); }
  const char *unreadable_why() const { return files_.unreadable_why(); }
  bool no_memory() const { return files_.no_memory(); }
  // Space of the preset area in KB (for the web editor); false without flash.
  bool Usage(uint32_t &used_kb, uint32_t &total_kb) const;

private:
  bool ok_ = false;
  const char *status_ = "";
  int removed_ = 0;
  PresetFiles files_;
};

}  // namespace tt
