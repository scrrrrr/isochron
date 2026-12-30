// isochron – trigger inputs TR1 to TR4
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// After O_C / Phazerville OC_digital_inputs.cpp (Patrick Dowling, djphazer). Modified.
#include "hal/trig_in.h"
#include <Arduino.h>
#include "config.h"
#include "hal/pins.h"

namespace tt {

volatile uint32_t TrigIn::count_[4];
volatile uint32_t TrigIn::last_ts_[4];
volatile uint32_t TrigIn::prev_ts_[4];
volatile uint32_t TrigIn::min_dt_[4];
uint32_t TrigIn::seen_[4];
volatile uint32_t TrigIn::edges_ = 0;
TrigIn::EdgeFn TrigIn::on_edge_ = nullptr;

namespace {
void FASTRUN Isr0() { TrigIn::OnEdge(0); }
void FASTRUN Isr1() { TrigIn::OnEdge(1); }
void FASTRUN Isr2() { TrigIn::OnEdge(2); }
void FASTRUN Isr3() { TrigIn::OnEdge(3); }
void (*const kIsr[4])() = {Isr0, Isr1, Isr2, Isr3};
}

void TrigIn::Init() {
  for (int n = 0; n < 4; ++n) {
    count_[n] = last_ts_[n] = prev_ts_[n] = seen_[n] = 0;
    pinMode(pins::ctl.tr[n], INPUT_PULLUP);
    attachInterrupt(pins::ctl.tr[n], kIsr[n], FALLING);
  }
  NVIC_SET_PRIORITY(IRQ_GPIO6789, kPrioTrigIrq);
}

void FASTRUN TrigIn::OnEdge(int n) {
  // Called immediately on every rising edge: note the time and count.
  const uint32_t now = ARM_DWT_CYCCNT;
  if (count_[n] > 0) {
    const uint32_t dt = now - last_ts_[n];
    if (min_dt_[n] == 0 || dt < min_dt_[n]) min_dt_[n] = dt;
  }
  prev_ts_[n] = last_ts_[n];
  last_ts_[n] = now;
  count_[n] = count_[n] + 1;
  if (on_edge_) on_edge_(n, now);
}

void FASTRUN TrigIn::Scan() {
  // Which inputs have received new triggers since the previous pass?
  uint32_t e = 0;
  for (int n = 0; n < 4; ++n) {
    const uint32_t c = count_[n];
    if (c != seen_[n]) {
      seen_[n] = c;
      e |= 1u << n;
    }
  }
  edges_ = e;
}

bool TrigIn::gate(int n) {
  // The input stage inverts the signal: pin low means gate on.
  return !digitalReadFast(pins::ctl.tr[n]);
}

}
