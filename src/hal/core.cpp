// isochron – the firmware's heartbeat
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Init order and ISR structure after O_C / Phazerville Main.cpp
// (C) Patrick Dowling, Max Stadler, Tim Churches, djphazer. Modified for isochron.
#include "hal/core.h"
#include <Arduino.h>
#include "config.h"
#include "hal/adc.h"
#include "hal/calibration.h"
#include "hal/controls.h"
#include "hal/dac8565.h"
#include "hal/pins.h"
#include "hal/sh1106.h"
#include "hal/spi_bus.h"
#include "hal/trig_in.h"
#include "hal/time64.h"

namespace tt {

Core::TickFn Core::app_tick_ = nullptr;
bool Core::edge_mode_ = false;
volatile uint32_t Core::ticks_ = 0;
volatile uint32_t Core::isr_max_ = 0;
volatile uint32_t Core::isr_avg_ = 0;
volatile uint32_t Core::gap_max_ = 0;
volatile uint32_t Core::last_start_ = 0;

namespace {
IntervalTimer core_timer;
IntervalTimer ui_timer;
void CoreThunk() { Core::CoreIsr(); }
void UiThunk() { Core::UiIsr(); }
}

void Core::OutputsToZeroEarly() {
  Calibration::Load();
  spi::Init();
  Dac8565::Init(Calibration::data().flip_controls());
}

bool Core::InitHardware() {
  // Display reset first: its waiting time runs while the rest is set up.
  Sh1106::BeginReset();
  const bool cal = Calibration::Load();
  const CalData &c = Calibration::data();
  pins::Init(c.flip_controls());

  spi::Init();
  // Outputs to 0 V first, then the display, so the start screen appears as
  // early as possible. O_C waits 400 ms here for the CV inputs to settle; we
  // don't: nothing reads the CV inputs before the start screen has ended
  // (over 2 s), and the input smoothing settles by itself long before that.
  Dac8565::Init(c.flip_controls());
  Sh1106::Init(c.display_offset, c.flip_screen());
  TrigIn::Init();
  Adc::Init(c.flip_controls());
  Controls::Init(c.enc_l_reversed(), c.enc_r_reversed());
  return cal;
}

void Core::Start(TickFn app_tick) {
  app_tick_ = app_tick;
  core_timer.begin(CoreThunk, kCoreIsrPeriodUs);
  core_timer.priority(kPrioCoreIsr);
  ui_timer.begin(UiThunk, kUiIsrPeriodUs);
  ui_timer.priority(kPrioUiIsr);
}

void FASTRUN Core::CoreIsr() {
  const uint32_t t0 = ARM_DWT_CYCCNT;
  if (last_start_) {
    const uint32_t gap = t0 - last_start_;
    if (gap > gap_max_) gap_max_ = gap;
  }
  last_start_ = t0;

  // Fixed order on every heartbeat:
  // 1. write the outputs (values from the previous pass)
  // 2. send a piece of the display after them
  // 3. evaluate the CV inputs
  // 4. take in new triggers
  // 5. the application calculates the next output values
  Time::Now();
  // Without edge mode (calibration) the heartbeat writes the DAC. With the display sent
  // in pieces, DAC words on every heartbeat filled the line just before the piece check,
  // so no piece ever went out and the start screen stayed: then the DAC is written on
  // every 8th heartbeat only (about 2 kHz, plenty for it).
  if (!edge_mode_ && (!Sh1106::piece_mode() || (ticks_ & 7u) == 0)) Dac8565::Update();
  Sh1106::Update();
  Adc::Scan();
  TrigIn::Scan();
  const uint32_t t = ticks_ + 1;
  ticks_ = t;
  if (app_tick_) app_tick_(t);

  // Measure how long the pass took (for the SYS page).
  const uint32_t dt = ARM_DWT_CYCCNT - t0;
  if (dt > isr_max_) isr_max_ = dt;
  isr_avg_ = isr_avg_ - (isr_avg_ >> 4) + dt;
}

void FASTRUN Core::UiIsr() {
  Controls::Poll();
}

float Core::isr_load_percent() {
  const float period_cycles = (float)F_CPU_ACTUAL * kCoreIsrPeriodUs / 1e6f;
  return 100.0f * (float)isr_cycles_avg() / period_cycles;
}

}
