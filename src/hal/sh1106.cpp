// isochron – the display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "hal/sh1106.h"
#include <Arduino.h>
#include <string.h>
#include "config.h"
#include "hal/pins.h"
#include "hal/spi_bus.h"
#include "hal/edge_timer.h"

namespace tt {

uint8_t Sh1106::frames_[2][kFrameSize] __attribute__((aligned(32)));
volatile uint8_t Sh1106::write_idx_ = 0;
volatile bool Sh1106::frame_ready_ = false;
volatile int8_t Sh1106::sending_ = -1;
volatile uint8_t Sh1106::page_ = 0;
volatile uint8_t Sh1106::page_state_ = 0;
volatile uint32_t Sh1106::frames_sent_ = 0;
volatile uint32_t Sh1106::page_retries_ = 0;
volatile int16_t Sh1106::pending_contrast_ = -1;
volatile int8_t Sh1106::pending_power_ = -1;
bool Sh1106::piece_mode_ = false;
volatile bool Sh1106::piece_active_ = false;
uint8_t Sh1106::sub_ = 0;
volatile uint8_t Sh1106::win_[4] = {0, kPages - 1, 0, 7};
uint8_t Sh1106::cur_[4] = {0, kPages - 1, 0, 7};

namespace {

uint8_t data_start_seq[3] = {
  0x10,
  0x02,
  0xB0,
};

constexpr int kFlipCmdA = 12;
constexpr int kFlipCmdB = 13;
constexpr int kContrastValue = 17;

uint8_t init_seq[] = {
  0xAE,
  0xD5, 0x80,
  0xA8, 0x3F,
  0xD3, 0x00,
  0x40,
  0x8D, 0x14,
  0x20, 0x00,
  0xA1,
  0xC8,
  0xDA, 0x12,
  0x81, 0xCF,
  0xD9, 0xF1,
  0xDB, 0x40,
  0x2E,
  0xA4,
  0xA6,
};

uint8_t display_on_seq[] = {0xAF};

const uint32_t *page_src = nullptr;
int page_words = 0;

void PageIsrThunk() { Sh1106::PageIsr(); }

}

namespace {
uint32_t reset_start_us = 0;
}

void Sh1106::BeginReset() {
  pinMode(pins::kOledCs, OUTPUT);
  pinMode(pins::kOledRst, OUTPUT);
  pinMode(pins::kOledDc, OUTPUT);
  digitalWriteFast(pins::kOledCs, HIGH);
  digitalWriteFast(pins::kOledDc, LOW);
  digitalWriteFast(pins::kOledRst, LOW);
  reset_start_us = micros();
}

void Sh1106::Init(uint8_t column_offset, bool flip180, uint8_t contrast) {
  data_start_seq[1] = column_offset & 0x0F;
  init_seq[kFlipCmdA] = flip180 ? 0xA0 : 0xA1;
  init_seq[kFlipCmdB] = flip180 ? 0xC0 : 0xC8;
  init_seq[kContrastValue] = contrast;

  // Reset: the SH1106 needs at least 10 µs low and is ready a few µs after the
  // line goes high (data sheet). We keep 1 ms each, 100 times the minimum; the
  // old 20 + 20 ms (taken over from O_C) only delayed the start screen.
  if (!reset_start_us) BeginReset();
  while (micros() - reset_start_us < 1000) {}
  digitalWriteFast(pins::kOledRst, HIGH);
  delay(1);

  digitalWriteFast(pins::kOledCs, LOW);
  // Restart the display and send the basic settings.
  spi::SendBlocking(init_seq, sizeof(init_seq));
  digitalWriteFast(pins::kOledCs, HIGH);
  delayMicroseconds(1);

  // Clear the display's image memory, then switch it on.
  static uint8_t empty[kPageSize];
  memset(empty, 0, sizeof(empty));
  for (int p = 0; p < kPages; ++p) {
    data_start_seq[2] = 0xB0 | p;
    digitalWriteFast(pins::kOledDc, LOW);
    digitalWriteFast(pins::kOledCs, LOW);
    spi::SendBlocking(data_start_seq, sizeof(data_start_seq));
    digitalWriteFast(pins::kOledDc, HIGH);
    spi::SendBlocking(empty, sizeof(empty));
    digitalWriteFast(pins::kOledCs, HIGH);
    delayMicroseconds(1);
  }
  digitalWriteFast(pins::kOledDc, LOW);
  digitalWriteFast(pins::kOledCs, LOW);
  spi::SendBlocking(display_on_seq, sizeof(display_on_seq));
  digitalWriteFast(pins::kOledCs, HIGH);

  memset(frames_, 0, sizeof(frames_));

  // From now on, sending runs in the background, chained to the outputs.
  LPSPI4_IER = 0;
  LPSPI4_SR = 0x3F00;
  LPSPI4_FCR = LPSPI_FCR_RXWATER(0) | LPSPI_FCR_TXWATER(3);
  attachInterruptVector(IRQ_LPSPI4, PageIsrThunk);
  NVIC_CLEAR_PENDING(IRQ_LPSPI4);
  NVIC_SET_PRIORITY(IRQ_LPSPI4, kPrioSpiIrq);
  NVIC_ENABLE_IRQ(IRQ_LPSPI4);
}

uint8_t *Sh1106::BeginFrame() {
  if (frame_ready_) return nullptr;
  if (sending_ == (int8_t)write_idx_) return nullptr;
  return frames_[write_idx_];
}

void Sh1106::EndFrame() { EndFrameWindow(0, kPages - 1, 0, 7); }

void Sh1106::EndFrameWindow(uint8_t p0, uint8_t p1, uint8_t b0, uint8_t b1) {
  win_[0] = p0;
  win_[1] = p1 < kPages ? p1 : kPages - 1;
  win_[2] = b0;
  win_[3] = b1 < 8 ? b1 : 7;
  frame_ready_ = true;
}

volatile uint32_t Sh1106::last_wait = 0;

void FASTRUN Sh1106::ReleaseBus() {
  last_wait = 0;
  if (!piece_active_) return;
  const uint32_t c0 = ARM_DWT_CYCCNT;
  while (!(LPSPI4_SR & LPSPI_SR_TCF)) {}
  last_wait = ARM_DWT_CYCCNT - c0;
  digitalWriteFast(pins::kOledCs, HIGH);
  piece_active_ = false;
  LPSPI4_IER = 0;
}

void FASTRUN Sh1106::UpdatePieces() {
  constexpr uint32_t kPieceQuiet = F_CPU / 100000;
  noInterrupts();
  if (piece_active_ || (LPSPI4_SR & LPSPI_SR_MBF) || (LPSPI4_FSR & 0x1F) ||
      !EdgeTimer::QuietFor(kPieceQuiet)) {
    interrupts();
    return;
  }
  uint32_t cmd = 0;
  bool data = false;
  const uint32_t *src = nullptr;
  if (pending_contrast_ >= 0) {
    cmd = (0x81u << 16) | ((uint32_t)pending_contrast_ << 8) | 0xE3u;
    pending_contrast_ = -1;
  } else if (pending_power_ >= 0) {
    cmd = ((pending_power_ ? 0xAFu : 0xAEu) << 16) | 0xE3E3u;
    pending_power_ = -1;
  } else {
    if (sending_ < 0) {
      if (!frame_ready_) {
        interrupts();
        return;
      }
      sending_ = write_idx_;
      write_idx_ ^= 1;
      for (int i = 0; i < 4; ++i) cur_[i] = win_[i];
      frame_ready_ = false;
      page_ = cur_[0];
      sub_ = 0;
    }
    if (sub_ == 0) {
      cmd = ((0x10u | cur_[2]) << 16) | (data_start_seq[1] << 8) | (0xB0u | page_);
      sub_ = cur_[2] + 1;
    } else {
      data = true;
      src = reinterpret_cast<const uint32_t *>(frames_[sending_] + page_ * kPageSize + (sub_ - 1) * 16);
      if (++sub_ > cur_[3] + 1) sub_ = 0;
    }
    if (sub_ == 0 && data) {
      if (++page_ > cur_[1]) {
        sending_ = -1;
        ++frames_sent_;
      }
    }
  }
  piece_active_ = true;
  digitalWriteFast(pins::kOledDc, data ? HIGH : LOW);
  digitalWriteFast(pins::kOledCs, LOW);
  LPSPI4_SR = LPSPI_SR_TCF;
  if (data) {
    LPSPI4_TCR = (LPSPI4_TCR & 0xF8000000) | LPSPI_TCR_FRAMESZ(127) | LPSPI_TCR_PCS(3) |
                 LPSPI_TCR_RXMSK | LPSPI_TCR_BYSW;
    for (int i = 0; i < 4; ++i) LPSPI4_TDR = src[i];
  } else {
    LPSPI4_TCR = (LPSPI4_TCR & 0xF8000000) | LPSPI_TCR_FRAMESZ(23) | LPSPI_TCR_PCS(3) | LPSPI_TCR_RXMSK;
    LPSPI4_TDR = cmd;
  }
  LPSPI4_IER = LPSPI_IER_TCIE;
  interrupts();
}

void FASTRUN Sh1106::Update() {
  if (piece_mode_) {
    UpdatePieces();
    return;
  }
  static uint8_t tick = 0;
  if (++tick < kDisplayTickDivider) return;
  tick = 0;
  if (sending_ < 0) {
    if (!frame_ready_) return;
    sending_ = write_idx_;
    write_idx_ ^= 1;
    frame_ready_ = false;
    page_ = 0;
  }
  if (page_ < kPages) {
    if (SendPage(page_, frames_[sending_] + page_ * kPageSize))
      ++page_;
    else
      ++page_retries_;
  } else if (!busy()) {
    sending_ = -1;
    ++frames_sent_;
  }
}

bool FASTRUN Sh1106::SendPage(uint8_t index, const uint8_t *data) {
  if (page_state_) return false;
  data_start_seq[2] = 0xB0 | index;
  page_state_ = 1;
  page_src = reinterpret_cast<const uint32_t *>(data);
  page_words = kPageSize >> 2;
  LPSPI4_IER = LPSPI_IER_TCIE;
  return true;
}

void FASTRUN Sh1106::PageIsr() {
  IMXRT_LPSPI_t *lpspi = &IMXRT_LPSPI4_S;
  const uint32_t status = lpspi->SR;
  if (piece_mode_) {
    // A piece is complete: release the display's chip select.
    lpspi->IER = 0;
    if (piece_active_ && (status & LPSPI_SR_TCF)) {
      digitalWriteFast(pins::kOledCs, HIGH);
      piece_active_ = false;
    }
    return;
  }
  lpspi->SR = status;

  // A piece of the display is sent in several small steps:
  // 1 = send the address, 2 = switch to data, 3 = top up the data,
  // 4 = done, release the line again.
  switch (page_state_) {
    case 1:
    case 5: {
      digitalWriteFast(pins::kOledDc, LOW);
      digitalWriteFast(pins::kOledCs, LOW);
      lpspi->TCR = (lpspi->TCR & 0xF8000000) | LPSPI_TCR_FRAMESZ(23) |
                   LPSPI_TCR_PCS(3) | LPSPI_TCR_RXMSK;
      // Settings ride in front of the page address as 3-byte commands, padded
      // with NOP (0xE3): contrast = 0x81 value, power = 0xAE (off) / 0xAF (on).
      const int16_t c = pending_contrast_;
      const int8_t p = pending_power_;
      if (c >= 0) {
        pending_contrast_ = -1;
        lpspi->TDR = (0x81u << 16) | ((uint32_t)c << 8) | 0xE3u;
        page_state_ = 5;
      } else if (p >= 0) {
        pending_power_ = -1;
        lpspi->TDR = ((p ? 0xAFu : 0xAEu) << 16) | (0xE3u << 8) | 0xE3u;
        page_state_ = 5;
      } else {
        lpspi->TDR = (data_start_seq[0] << 16) | (data_start_seq[1] << 8) | data_start_seq[2];
        page_state_ = 2;
      }
      lpspi->IER = LPSPI_IER_TCIE;
      return;
    }

    case 2: {
      digitalWriteFast(pins::kOledDc, HIGH);
      lpspi->CR |= LPSPI_CR_RRF | LPSPI_CR_RTF;
      lpspi->IER = LPSPI_IER_TDIE;
      constexpr uint32_t nbits = kPageSize * 8;
      lpspi->TCR = (lpspi->TCR & 0xF8000000) | LPSPI_TCR_FRAMESZ(nbits - 1) |
                   LPSPI_TCR_PCS(3) | LPSPI_TCR_RXMSK | LPSPI_TCR_BYSW;
      page_state_ = 3;
      return;
    }

    case 3: {
      if (!(status & LPSPI_SR_TDF)) return;
      const int space = 16 - (lpspi->FSR & 0x1F);
      if (space < page_words) {
        lpspi->IER = LPSPI_IER_TDIE;
        for (int i = 0; i < space; ++i) {
          lpspi->TDR = *page_src++;
          asm volatile("dsb" ::: "memory");
        }
        page_words -= space;
      } else {
        lpspi->IER = LPSPI_IER_TCIE;
        for (int i = 0; i < page_words; ++i) {
          lpspi->TDR = *page_src++;
          asm volatile("dsb" ::: "memory");
        }
        page_words = 0;
        page_state_ = 4;
      }
      return;
    }

    default:
      digitalWriteFast(pins::kOledCs, HIGH);
      lpspi->IER = 0;
      page_state_ = 0;
      return;
  }
}

}
