// isochron – the four outputs
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Derived from O_C OC_DAC.cpp (C) Andrew Kroll, Patrick Dowling, Max Stadler and
// Phazerville OC_DAC (T4 branch, Paul Stoffregen, Nicholas J. Michalek). Modified.
#include "hal/dac8565.h"
#include <Arduino.h>
#include "hal/calibration.h"
#include "hal/dac_words.h"
#include "hal/pins.h"
#include "hal/sh1106.h"

namespace tt {

volatile uint16_t Dac8565::codes_[4] = {0, 0, 0, 0};
uint8_t Dac8565::map_[4] = {0, 1, 2, 3};
volatile uint32_t Dac8565::skipped_ = 0;
volatile bool Dac8565::simultaneous_ = true;

void Dac8565::Init(bool flip) {
  if (flip) {
    for (int i = 0; i < 4; ++i) map_[i] = 3 - i;
  }
  // Bring the chip out of reset and set all outputs to 0 V.
  pinMode(pins::kDacRst, OUTPUT);
  digitalWriteFast(pins::kDacRst, HIGH);
  for (int i = 0; i < 4; ++i) codes_[i] = Calibration::MillivoltsToDac(i, 0);
  Update();
}

void FASTRUN Dac8565::WriteNow() {
  // Only the changed channels go out; the last of them updates all four outputs
  // at the same moment. One edge = one word (1 us) instead of four (4 us).
  static uint16_t sent[4];
  static bool sent_valid = false;
  uint8_t list[4];
  int n = 0;
  for (int ch = 0; ch < 4; ++ch) {
    const uint16_t code = codes_[map_[ch]];
    if (!sent_valid || code != sent[ch]) list[n++] = (uint8_t)ch;
  }
  if (n == 0) return;
  Sh1106::ReleaseBus();
  LPSPI4_TCR = (LPSPI4_TCR & 0xF8000000) | LPSPI_TCR_FRAMESZ(23) | LPSPI_TCR_PCS(0) | LPSPI_TCR_RXMSK;
  for (int i = 0; i < n; ++i) {
    const int ch = list[i];
    const uint16_t code = codes_[map_[ch]];
    sent[ch] = code;
    if (i == n - 1) {
      LPSPI4_SR = LPSPI_SR_TCF;
      LPSPI4_TDR = DacWordStoreUpdateAll(ch, code);
    } else {
      LPSPI4_TDR = DacWordStoreOnly(ch, code);
    }
  }
  sent_valid = true;
}

void FASTRUN Dac8565::Update() {
  // If a piece of the display is still on the line, skip this time.
  // The outputs then simply keep their value until the next pass.
  if (Sh1106::busy()) {
    ++skipped_;
    return;
  }
  LPSPI4_TCR = (LPSPI4_TCR & 0xF8000000) | LPSPI_TCR_FRAMESZ(23) |
               LPSPI_TCR_PCS(0) | LPSPI_TCR_RXMSK;
  // A, B and C go into the DAC's buffers; the word for D then switches all
  // four outputs at the same moment (see dac_words.h).
  for (int ch = 0; ch < 4; ++ch) {
    if (ch == 3) LPSPI4_SR = LPSPI_SR_TCF;
    const uint16_t code = codes_[map_[ch]];
    LPSPI4_TDR = simultaneous_ ? DacWord(ch, code) : DacWordSeparate(ch, code);
  }
}

}
