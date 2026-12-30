// isochron – the firmware's heartbeat
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Two timers drive everything: about 16,667 times per second the
// outputs are written, a piece of the display is sent, the inputs are read and
// the next output values are calculated. A thousand times per second the
// controls are read.
#pragma once
#include <stdint.h>

namespace tt {

class Core {
public:
  using TickFn = void (*)(uint32_t tick);

  // Switches on all the hardware in the right order.
  // true = calibration found.
  static bool InitHardware();
  // Outputs to 0 V as early as possible: from the Teensy's start-up hook, before its
  // 300 ms wait for USB. Until then the DAC holds its power-on level.
  static void OutputsToZeroEarly();
  // Starts the heartbeat. app_tick is called on every pass
  // and must finish quickly.
  static void Start(TickFn app_tick);
  // Firmware: the outputs are written only by the edge interrupt (edge_timer),
  // the heartbeat no longer writes them.
  static void SetEdgeMode(bool on) { edge_mode_ = on; }

  static uint32_t ticks() { return ticks_; }

  // Load, for the SYS test page.
  static uint32_t isr_cycles_max() { return isr_max_; }
  static uint32_t isr_cycles_avg() { return isr_avg_ >> 4; }
  static void reset_stats() { isr_max_ = 0; }
  // Longest time between two heartbeats since ResetGap(), in CPU cycles. Normally
  // one period (60 µs); anything longer means the heartbeat was held up, e.g. by a
  // flash write with interrupts disabled (test T17).
  static uint32_t gap_cycles_max() { return gap_max_; }
  static void ResetGap() { gap_max_ = 0; }
  static float isr_load_percent();

  static void CoreIsr();
  static void UiIsr();

private:
  static TickFn app_tick_;
  static bool edge_mode_;
  static volatile uint32_t ticks_;
  static volatile uint32_t isr_max_;
  static volatile uint32_t isr_avg_;
  static volatile uint32_t gap_max_;
  static volatile uint32_t last_start_;
};

}
