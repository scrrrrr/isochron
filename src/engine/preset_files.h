// isochron – your presets 01–32 kept as JSON in flash
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// All presets live in one file, /presets.json (format of docs/PRESET_JSON.md,
// "isochron-preset-list"). The Teensy 4.0 flash area has only eight blocks of 32
// KB, and littlefs gives every file at least one block, so one file per preset
// filled it after a few presets. A deleted preset stays in the file, marked
// "deleted", until something else is stored in its slot, so Undo Delete also
// works after power-off.
#pragma once
#include <stddef.h>
#include "engine/presets.h"
#include "engine/preset_json.h"

namespace tt {

// The few file operations the presets need; LittleFS on the Teensy, RAM in the tests.
class FileStore {
public:
  virtual ~FileStore() {}
  // Length read, or -1 if the file does not exist or is longer than 'size'.
  virtual int Read(const char *path, char *buf, size_t size) = 0;
  // Replaces the file as a whole: after a power cut it holds the old or the new content.
  virtual bool Write(const char *path, const char *data, size_t len) = 0;
  virtual bool Remove(const char *path) = 0;  // true also if there was no such file
  // Gives a file another name (replacing one of that name).
  virtual bool Rename(const char *from, const char *to) = 0;
  // What went wrong last, in a few words for the display ("open", "rename" …).
  virtual const char *Error() const { return ""; }
};

class PresetFiles : public PresetBackend {
public:
  static constexpr const char *kPath = "/presets.json";
  static constexpr const char *kBadPath = "/presets.bad";  // a damaged list is kept here

  // records: the store's presets 01–32 (PresetStore::records()), so they are kept in RAM
  // once. Without, the files keep their own copy (host tests).
  explicit PresetFiles(FileStore *fs, PresetRecord *records = nullptr)
      : fs_(fs), cache_(records ? records : new PresetRecord[kUserPresetSlots]), own_(!records) {}
  ~PresetFiles() override { if (own_) delete[] cache_; }
  PresetFiles(const PresetFiles &) = delete;
  PresetFiles &operator=(const PresetFiles &) = delete;
  bool Read(int slot, PresetRecord &r) override;
  bool Write(int slot, const PresetRecord &r) override;
  bool WriteMany(const PresetRecord *user, uint64_t mask) override;

  // Reads the list once; called by Read too.
  void Load();
  // Writes the list as it is now.
  bool Save();
  // The list could not be read and was moved to /presets.bad.
  bool damaged() const { return damaged_; }
  // Presets that could not be read (bit n-1 = slot n); they count as empty,
  // their text is kept and written back until something else is stored in the slot.
  uint32_t unreadable() const { return keep_.bad; }
  const char *unreadable_why() const { return keep_.why; }
  // The list could not be read for want of memory: presets are not available, and
  // nothing is written, so the list stays as it is for the next start.
  bool no_memory() const { return no_memory_; }
  // Why the last write failed, e.g. "json", "write -28", "verify"; "" if it worked.
  const char *LastError() const { return error_; }

private:
  bool Fail(const char *what);
  void Mark(uint64_t mask);  // these slots get new content: their kept text goes
  FileStore *fs_;
  PresetRecord *cache_;
  bool own_;
  PresetListKeep keep_;
  bool loaded_ = false, damaged_ = false, no_memory_ = false;
  const char *error_ = "";
};

}  // namespace tt
