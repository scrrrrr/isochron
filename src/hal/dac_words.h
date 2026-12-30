// isochron – the 24-bit words sent to the DAC8565
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// All four outputs change at exactly the same moment: A, B and C are only
// written into the DAC's buffers ("single-channel store"); the word for D
// writes its buffer and updates all four outputs together ("simultaneous
// update"). O_C and Phazerville update each channel on its own, so output D
// used to change about 2.4 µs after output A. Bits DB23..DB16 (TI DAC8565 data
// sheet): 0 0 LD1 LD0 0 SEL1 SEL0 PD0.
#pragma once
#include <stdint.h>

namespace tt {

constexpr uint32_t kDacStore[3] = {0x00, 0x02, 0x04};  // A, B, C: buffer only
constexpr uint32_t kDacStoreDUpdateAll = 0x26;          // D: buffer, then all four outputs

// Word for output slot ch (0 = A … 3 = D, sent in this order). The output stage
// inverts the voltage, so the code is mirrored here.
constexpr uint32_t DacWord(int ch, uint16_t code) {
  return ((ch < 3 ? kDacStore[ch] : kDacStoreDUpdateAll) << 16) | (0xFFFFu - code);
}

// Only the channels that change are sent (fewer bits on the line, R1): every
// changed channel but the last is stored in its buffer, the last one stores and
// then updates all four outputs together; unchanged channels keep their buffer.
constexpr uint32_t DacWordStoreOnly(int ch, uint16_t code) {
  return ((uint32_t)(ch << 1) << 16) | (0xFFFFu - code);
}
constexpr uint32_t DacWordStoreUpdateAll(int ch, uint16_t code) {
  return ((0x20u | (uint32_t)(ch << 1)) << 16) | (0xFFFFu - code);
}
static_assert(DacWordStoreUpdateAll(3, 0) >> 16 == kDacStoreDUpdateAll, "same command as before for D");
static_assert(DacWordStoreOnly(2, 0) >> 16 == 0x04, "same command as before for C");

// The O_C / Phazerville way, kept only for the comparison in the hardware test:
// every channel updates on its own word.
constexpr uint32_t DacWordSeparate(int ch, uint16_t code) {
  return ((0x10u | (uint32_t)(ch << 1)) << 16) | (0xFFFFu - code);
}

}  // namespace tt
