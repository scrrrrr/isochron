// isochron – your presets 01–32 in the Teensy's program flash
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "hal/preset_flash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <LittleFS.h>

namespace tt {

namespace {
// LittleFS_Program with access to littlefs itself, for error codes.
class ProgramFs : public LittleFS_Program {
public:
  lfs_t *raw() { return &lfs; }
  int Blocks() const { return (int)config.block_count; }
};
ProgramFs flash_fs;
constexpr uint32_t kFlashBytes = 256 * 1024;

char err_text[24] = "";
bool Note(const char *what, int code) {
  snprintf(err_text, sizeof err_text, "%s %d", what, code);
  return false;
}

class LittleFsStore : public FileStore {
public:
  int Read(const char *path, char *buf, size_t size) override {
    lfs_t *fs = flash_fs.raw();
    lfs_file_t f;
    if (lfs_file_open(fs, &f, path, LFS_O_RDONLY) < 0) return -1;
    const lfs_soff_t n = lfs_file_size(fs, &f);
    const bool whole = n >= 0 && (size_t)n <= size && lfs_file_read(fs, &f, buf, n) == n;
    lfs_file_close(fs, &f);
    return whole ? (int)n : -1;
  }
  bool Write(const char *path, const char *data, size_t len) override {
    err_text[0] = 0;
    char tmp[40];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    lfs_t *fs = flash_fs.raw();
    lfs_file_t f;
    int r = lfs_file_open(fs, &f, tmp, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC);
    if (r < 0) return Note("open", r);
    const lfs_ssize_t w = lfs_file_write(fs, &f, data, len);
    r = lfs_file_close(fs, &f);
    if (w < 0 || w != (lfs_ssize_t)len || r < 0) {
      lfs_remove(fs, tmp);
      return w < 0 ? Note("write", (int)w) : r < 0 ? Note("close", r) : Note("short", (int)w);
    }
    r = lfs_rename(fs, tmp, path);
    return r >= 0 || Note("rename", r);
  }
  bool Remove(const char *path) override {
    const int r = lfs_remove(flash_fs.raw(), path);
    return r >= 0 || r == LFS_ERR_NOENT || Note("remove", r);
  }
  bool Rename(const char *from, const char *to) override {
    const int r = lfs_rename(flash_fs.raw(), from, to);
    return r >= 0 || Note("rename", r);
  }
  const char *Error() const override { return err_text; }
};
LittleFsStore store;

// Names isochron keeps in the root: the preset list and a damaged one.
bool KeepRoot(const char *n, bool dir) {
  return !dir && (!strcmp(n, "presets.json") || !strcmp(n, "presets.bad"));
}

// Removes anything else (half-written files, folders) so the presets have room.
// Returns the number of files removed.
int CleanUp() {
  constexpr int kMax = 64;
  static char names[kMax][48];
  int n = 0, removed = 0;
  File d = flash_fs.open("/");
  if (!d) return 0;
  for (File e = d.openNextFile(); e && n < kMax; e = d.openNextFile()) {
    const bool dir = e.isDirectory();
    if (!KeepRoot(e.name(), dir)) snprintf(names[n++], sizeof names[0], "/%s", e.name());
    e.close();
  }
  d.close();
  for (int i = 0; i < n; ++i) {
    File e = flash_fs.open(names[i]);
    const bool dir = e && e.isDirectory();
    if (dir) {
      static char inner[64][48];
      int m = 0;
      for (File f = e.openNextFile(); f && m < 64; f = e.openNextFile()) {
        snprintf(inner[m++], sizeof inner[0], "%s/%s", names[i], f.name());
        f.close();
      }
      e.close();
      for (int k = 0; k < m; ++k) removed += flash_fs.remove(inner[k]);
    } else if (e) {
      e.close();
    }
    removed += flash_fs.remove(names[i]);
  }
  return removed;
}
}  // namespace

PresetFlash::PresetFlash(PresetRecord *records) : files_(&store, records) {}

bool PresetFlash::Usage(uint32_t &used_kb, uint32_t &total_kb) const {
  if (!ok_) return false;
  used_kb = (uint32_t)(flash_fs.usedSize() / 1024);
  total_kb = (uint32_t)(flash_fs.totalSize() / 1024);
  return true;
}

bool PresetFlash::Begin() {
  ok_ = flash_fs.begin(kFlashBytes);
  if (!ok_) {
    status_ = "no flash";
    return false;
  }
  removed_ = CleanUp();
  files_.Load();
  return ok_;
}

const char *PresetFlash::Status() {
  if (!ok_) return status_;
  static char buf[32];
  const int used = lfs_fs_size(flash_fs.raw());
  const char *e = *status_ ? status_ : files_.LastError();
  snprintf(buf, sizeof buf, "%d/%d blocks%s%s", used, flash_fs.Blocks(), *e ? " " : "", e);
  return buf;
}

}  // namespace tt
