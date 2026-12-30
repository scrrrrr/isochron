// isochron – your presets 01–32 kept as JSON in flash
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/preset_files.h"
#include <stdio.h>
#include <string.h>
#include "engine/preset_json.h"
#include "config.h"

namespace tt {

namespace {
TT_BIGMEM char buf_[kPresetListMax];
TT_BIGMEM char check_[kPresetListMax];
TT_BIGMEM char kept_[8 * 1024];
constexpr uint8_t kUsed = 1, kDeleted = 2;

void Seal(PresetRecord &r) {
  if (r.used == kUsed || r.used == kDeleted) SealRecord(r);
}
}  // namespace

bool PresetFiles::Fail(const char *what) {
  error_ = *fs_->Error() ? fs_->Error() : what;
  return false;
}

void PresetFiles::Load() {
  if (loaded_) return;
  loaded_ = true;
  for (int i = 0; i < kUserPresetSlots; ++i) {
    PresetRecord &r = cache_[i];
    memset((void *)&r, 0, sizeof r);
    DefaultSettings(r.s);
  }
  const int n = fs_->Read(kPath, buf_, sizeof buf_);
  if (n >= 0) {
    char err[64];
    keep_ = PresetListKeep();
    keep_.text = kept_;
    keep_.size = sizeof kept_;
    if (PresetListFromJson(buf_, (size_t)n, cache_, kUserPresetSlots, err, sizeof err, &keep_)) {
      for (int i = 0; i < kUserPresetSlots; ++i) Seal(cache_[i]);
      if (keep_.bad && !(fs_->Read(kBadPath, check_, sizeof check_) == n && memcmp(check_, buf_, (size_t)n) == 0))
        fs_->Write(kBadPath, buf_, (size_t)n);
      return;
    }
    for (int i = 0; i < kUserPresetSlots; ++i) cache_[i].used = 0;
    if (keep_.no_memory) {
      no_memory_ = true;
      return;
    }
    fs_->Remove(kBadPath);
    fs_->Rename(kPath, kBadPath);
    damaged_ = true;
  }
}

bool PresetFiles::Read(int slot, PresetRecord &r) {
  Load();
  if (slot < 1 || slot > kUserPresetSlots) return false;
  const PresetRecord &c = cache_[slot - 1];
  if (c.used != kUsed && c.used != kDeleted) return false;
  r = c;
  return true;
}

void PresetFiles::Mark(uint64_t mask) {
  keep_.bad &= ~(uint32_t)mask;
}

bool PresetFiles::Save() {
  error_ = "";
  if (no_memory_) return Fail("memory");
  // A name the file format cannot hold would make the list unreadable.
  for (int i = 0; i < kUserPresetSlots; ++i) {
    PresetRecord &r = cache_[i];
    if (r.used != kUsed && r.used != kDeleted) continue;
    r.name[kPresetNameLen] = 0;
    for (char *c = r.name; *c; ++c)
      if (!memchr(kNameChars, *c, kNumNameChars)) *c = '.';
    if (!r.name[0]) AutoPresetName(r.s, r.name, sizeof r.name);
    SealRecord(r);
  }
  const size_t n = PresetListToJson(cache_, kUserPresetSlots, buf_, sizeof buf_, &keep_);
  if (!n) return Fail("json");
  if (!fs_->Write(kPath, buf_, n)) return Fail("write");
  if (fs_->Read(kPath, check_, sizeof check_) != (int)n || memcmp(check_, buf_, n) != 0) return Fail("verify");
  return true;
}

bool PresetFiles::Write(int slot, const PresetRecord &r) {
  Load();
  if (slot < 1 || slot > kUserPresetSlots) return false;
  if (&cache_[slot - 1] != &r) cache_[slot - 1] = r;
  Mark(1ull << (slot - 1));
  return Save();
}

bool PresetFiles::WriteMany(const PresetRecord *user, uint64_t mask) {
  Load();
  for (int i = 0; i < kUserPresetSlots; ++i)
    if ((mask & (1ull << i)) && &cache_[i] != &user[i]) cache_[i] = user[i];
  Mark(mask);
  return Save();
}

}  // namespace tt
