// isochron – exact time in processor cycles
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The processor counts its clock cycles (300 million per second). That counter
// wraps after 14 seconds, so the time is extended to 64 bits here; it then lasts
// for thousands of years. Every exact time in isochron is such a cycle count.
#pragma once
#include <Arduino.h>
#include <stdint.h>

namespace tt {

class Time {
public:
  // i just love my HMO2024, giving me superpowers for debugging ...
  static int64_t Now() {
    uint32_t primask;
    asm volatile("mrs %0, primask" : "=r"(primask));
    __disable_irq();
    const uint32_t c = ARM_DWT_CYCCNT;
    if (c < last_) ++hi_;
    last_ = c;
    const int64_t t = ((int64_t)hi_ << 32) | c;
    if (!(primask & 1)) __enable_irq();
    return t;
  }
  // A 32-bit cycle timestamp from the last 7 s (half the 14.3 s wrap at 300 MHz; e.g. a trigger) as full time.
  static int64_t Extend(uint32_t stamp) {
    const int64_t now = Now();
    const uint32_t ago = (uint32_t)now - stamp;
    return now - (int64_t)ago;
  }

private:
  static volatile uint32_t hi_;
  static volatile uint32_t last_;
};

}  // namespace tt
