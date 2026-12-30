// isochron – the system settings and the current state as JSON Copyright (C) 2026
// alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// "System" is the left side of the module that no preset holds: the Setup preferences
// and the user scales. "Active" is what plays now – the content of a preset – with the
// preset it came from and whether it was changed since. Both have a file format of
// their own, read as strictly as a preset; see docs/EDITOR_LINK.md.
#pragma once
#include <stddef.h>
#include "engine/settings.h"

namespace tt {

static constexpr int kSystemJsonVersion = 1;
static constexpr size_t kSystemJsonMax = 1024;
static constexpr size_t kActiveJsonMax = 12288 + 128;

// {"format":"isochron-system","version":1,"contrast":80,"screen_saver_min":30,…} on one line.
size_t SystemToJson(const SetupPrefs &p, char *buf, size_t size);
// Strict: unknown fields and values out of range are refused; a missing field keeps
// the value in 'p'. On failure 'p' is unchanged and 'err' says why.
bool SystemFromJson(const char *text, size_t len, SetupPrefs &p, char *err, size_t err_size);

// {"format":"isochron-current","version":1,"from":5,"changed":true,"preset":{…}} on one line.
size_t CurrentToJson(const char *name, const Settings &s, int from, bool changed, char *buf, size_t size);
// The preset part of 's' and 'from' (0 = no preset) are set; the Setup preferences in 's'
// stay. "changed" is not read back: the module works it out itself.
bool CurrentFromJson(const char *text, size_t len, Settings &s, int &from, char *err, size_t err_size);

}  // namespace tt
