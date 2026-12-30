// isochron – scales for the quantiser
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Each scale is a 12-bit mask: bit 0 = root, bit 1 = minor second,
// ... bit 11 = major seventh. A set bit means: this note is allowed.
// The list: Off, 18 scales, User 1–3.
#pragma once
#include <stdint.h>

namespace tt {

struct Scale {
  const char* name;  // name on the display
  uint16_t mask;
};

static constexpr Scale kScales[] = {
    {"Chromatic", 0b1111'1111'1111},
    {"Major", 0b1010'1011'0101},
    {"Minor", 0b0101'1010'1101},
    {"Harm. Minor", 0b1001'1010'1101},
    {"Mel. Minor", 0b1010'1010'1101},
    {"Major Pent.", 0b0010'1001'0101},
    {"Minor Pent.", 0b0100'1010'1001},
    {"Blues", 0b0100'1110'1001},
    {"Dorian", 0b0110'1010'1101},
    {"Phrygian", 0b0101'1010'1011},
    {"Lydian", 0b1010'1101'0101},
    {"Mixolydian", 0b0110'1011'0101},
    {"Locrian", 0b0101'0110'1011},
    {"Whole Tone", 0b0101'0101'0101},
    {"Hirajoshi", 0b0001'1000'1101},
    {"In-Sen", 0b0100'1010'0011},
    {"Hung. Minor", 0b1001'1100'1101},
    {"Phryg. Dom.", 0b0101'1011'0011},
};

static constexpr int kNumBuiltinScales = sizeof(kScales) / sizeof(kScales[0]);
static constexpr int kNumUserScales    = 3;
// Choice in the menu: Off, the 18 scales, User 1–3
static constexpr int kNumScaleChoices = 1 + kNumBuiltinScales + kNumUserScales;

static_assert(kNumBuiltinScales == 18, "Scale list was fixed at 18 scales");

// The notes allowed for a choice (0 = Off, 1–18 kScales, 19–21 User 1–3) on a root
// (0–11 = C–B), bit 0 = C. 0 means: no quantising (Off, or an empty user scale).
inline uint16_t QuantMask(int scale, int root, const uint16_t user[kNumUserScales]) {
  uint16_t m = 0;
  if (scale >= 1 && scale <= kNumBuiltinScales) m = kScales[scale - 1].mask;
  else if (scale > kNumBuiltinScales && scale < kNumScaleChoices) m = user[scale - kNumBuiltinScales - 1];
  m &= 0x0FFF;
  root = ((root % 12) + 12) % 12;
  return (uint16_t)(((m << root) | (m >> (12 - root))) & 0x0FFF);
}

}  // namespace tt
