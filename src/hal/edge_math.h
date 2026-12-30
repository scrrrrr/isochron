// isochron – time comparisons of the edge alarm
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The alarm keeps the low 32 bits of its target, which wrap every 14.3 s at
// 300 MHz. Compared signed, a target more than 7.2 s away would look overdue.
// 'far' says the target lies beyond the longest sleep: then it is neither due
// nor overdue, whatever the 32-bit difference says.
#pragma once
#include <stdint.h>

namespace tt {

// More than 'late' cycles past the target?
inline bool EdgeOverdue(uint32_t now, uint32_t target, bool far, uint32_t late) {
  if (far) return false;
  return (int32_t)(now - target) > (int32_t)late;
}

// No alarm in the next 'cycles' (plus the spin lead)?
inline bool EdgeQuiet(uint32_t now, uint32_t target, bool far, uint32_t cycles, uint32_t lead) {
  if (far) return true;
  return (int32_t)(target - now) > (int32_t)cycles + (int32_t)lead;
}

}  // namespace tt
