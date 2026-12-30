// isochron – screen saver against OLED burn-in
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/screen_saver.h"
#include <string.h>

namespace tt {

namespace {
// The circle, one byte per row, bit 7 = left column.
constexpr uint8_t kRing[BeatScan::kSize] = {0x3C, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3C};
constexpr uint8_t kDisc[BeatScan::kSize] = {0x3C, 0x7E, 0xFF, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C};
}  // namespace

void BeatScan::Draw(uint8_t *frame, bool filled) const {
  memset(frame, 0, 128 * 8);
  const uint8_t *rows = filled ? kDisc : kRing;
  for (int r = 0; r < kSize; ++r) {
    const int y = y_ + r;
    for (int c = 0; c < kSize; ++c)
      if (rows[r] & (0x80 >> c)) frame[(y / 8) * 128 + x_ + c] |= (uint8_t)(1u << (y % 8));
  }
}

}  // namespace tt
