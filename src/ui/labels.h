// isochron – names of the outputs on the display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The outputs are always called A–D, like the jacks. Inputs and internal
// modulators keep their numbers, like the panel labels.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "engine/modulation.h"

namespace tt {

// The single character for output 'index' (0–3): 'A'…'D'.
char OutputChar(int index);

// "Out A". Writes into buf (at least 6 bytes) and returns buf.
const char* OutputName(int index, char* buf, size_t size);

// Name of a modulation source as shown in the routing lists:
// "Off", "CV 1", "TR 1", "Out A", "Int 1".
const char* ModSourceName(ModSource source, char* buf, size_t size);

}  // namespace tt
