// isochron – presets as JSON text (format "isochron-preset", version 1)
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// One preset is one small JSON file: its name, the clock, the input roles and the
// four outputs. The same text will be kept in flash and offered on the USB drive,
// so it must be easy to read and edit by hand. The field table is in
// docs/PRESET_JSON.md.
//
// Reading is strict: a file is either taken over completely or not at all, and an
// error says which field is wrong. Fields that are missing take their factory
// value, so a short hand-written file is enough.
#pragma once
#include <stddef.h>
#include "engine/presets.h"

namespace tt {

static constexpr int kPresetJsonVersion = 1;
// Enough for any preset written by PresetToJson (the longest, with all 32
// connections, is about 6 KB).
static constexpr size_t kPresetJsonMax = 12288;
// Longer input is refused before it is parsed.
static constexpr size_t kPresetJsonInputMax = 16384;

// Writes 'name' and the preset part of 's' (clock, outputs, input roles, Start
// Mode) as indented JSON with a final line break. Returns the length without
// the terminating zero, or 0 if 'size' is too small.
size_t PresetToJson(const char *name, const Settings &s, char *buf, size_t size);
// The same on one line without spaces, all fields written (the web editor link).
size_t PresetToJsonLine(const char *name, const Settings &s, char *buf, size_t size);

// Reads a preset. On success: true, 'name' (kPresetNameLen + 1 bytes) and the
// preset part of 's' are set; the Setup preferences in 's' stay as they are.
// On failure: false, 'name' and 's' are unchanged and 'err' says why, e.g.
// "outputs[2].width: 0 to 100".
bool PresetFromJson(const char *text, size_t len, char *name, Settings &s, char *err, size_t err_size);

// All presets 01–32 in one compact JSON text, as kept in flash (32 KB blocks there make
// one file per preset far too costly). Only slots in use or deleted are written. Returns
// the length, or 0 if 'size' is too small. The presets of the list in flash
// that could not be read, with their text, so they are written back unchanged (e.g.
// after going back to an older firmware that does not know a newer field yet).
struct PresetListKeep {
  char *text = nullptr;          // room for the kept texts (given by the caller)
  size_t size = 0, used = 0;
  uint32_t bad = 0;              // bit n-1: slot n could not be read and is left empty
  uint32_t at[32] = {}, len[32] = {};  // its text in 'text'; len 0: not kept (no room)
  bool no_memory = false;        // the JSON parser ran out of memory: the file is not damaged
  char why[72] = "";             // the first preset that failed and why, e.g. "07 outputs[2].width: 0 to 100"
};
// keep: the presets in 'keep' whose slot is empty in 'user' are written as they were found.
size_t PresetListToJson(const PresetRecord *user, int count, char *buf, size_t size,
                        const PresetListKeep *keep = nullptr);
// Reads such a text into user[0 … count-1] ('used' 0, 1 or 2; name and settings;
// magic and check are left to the caller). False and 'err' if it is not valid.
// Without 'keep' every preset must be readable. With 'keep' (the list in flash) the list
// is read leniently: a preset that cannot be read is left empty and noted in 'keep',
// fields of a newer version are skipped; false only if the text as a whole is not a list.
bool PresetListFromJson(const char *text, size_t len, PresetRecord *user, int count, char *err, size_t err_size,
                        PresetListKeep *keep = nullptr);

// Import of a list from the web editor: every preset is checked on its own; one that fails
// is refused with its reason and the others are taken. A name used twice among the user
// presets gets a number ("Verse" → "Verse2"), as when saving on the module; only if no
// number fits is the preset refused. False and 'err' only if the text as a whole is not a
// list.
struct PresetImport {
  int taken = 0, refused = 0, renamed = 0;
  uint32_t refused_mask = 0;          // bit n-1: slot n was refused (keep what it holds)
  struct Refusal { int slot; char why[64]; } refusal[32];  // slot 0: no slot given
  struct Rename { int slot; char name[kPresetNameLen + 1]; } rename[32];
};
// 'old': what the slots hold now; a refused slot keeps it, and its name counts as taken.
bool PresetListImport(const char *text, size_t len, PresetRecord *user, int count, PresetImport &res, char *err,
                      size_t err_size, const PresetRecord *old = nullptr);
// A name like 'name' that none of the user presets 01–32 except 'slot' uses ("Verse" →
// "Verse2", "Take 1" → "Take 2"); false if no number up to 99 fits. 'used(s)' says the
// name of slot s, or nullptr for an empty slot.
bool UniqueUserName(const char *name, int slot, const char *(*used)(int s, void *ctx), void *ctx, char *out,
                    size_t size);

// Sets the preset part of 't' to the values a missing field takes (format
// version 1, frozen; independent of the factory settings).
void PresetFormatDefaults(Settings &t);
// Room for the list: 32 presets of about 0.5 KB written compact (only what differs from
// the factory output), plus their connections (15–45 bytes each). 60 KB stays within two
// of the eight 32 KB flash blocks; 32 presets with every connection in use and set away
// from its defaults come to about 59 KB.
static constexpr size_t kPresetListMax = 60 * 1024;

}  // namespace tt
