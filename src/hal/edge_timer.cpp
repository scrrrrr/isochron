// isochron – the alarm clock for exact output edges
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "hal/edge_timer.h"
#include <Arduino.h>
#include "config.h"
#include "hal/time64.h"
#include "hal/edge_math.h"

namespace tt {

volatile uint32_t Time::hi_ = 0;
volatile uint32_t Time::last_ = 0;

EdgeTimer::Handler EdgeTimer::handler_ = nullptr;
float EdgeTimer::cpt_ = 2.0f;
volatile bool EdgeTimer::armed_ = false;
volatile uint32_t EdgeTimer::target32_ = 0;
volatile bool EdgeTimer::far_ = false;
volatile int32_t EdgeTimer::lateness_ = 0;
volatile uint32_t EdgeTimer::overdue_ = 0;
uint32_t EdgeTimer::missed_ = 0;

namespace {
void FASTRUN GptThunk() { EdgeTimer::Isr(); }
constexpr int64_t kMaxSleep = F_CPU;
}

void EdgeTimer::Init(Handler h) {
  handler_ = h;
  CCM_CCGR0 |= CCM_CCGR0_GPT2_BUS(CCM_CCGR_ON) | CCM_CCGR0_GPT2_SERIAL(CCM_CCGR_ON);
  GPT2_CR = 0;
  GPT2_PR = 0;
  GPT2_SR = 0x3F;
  GPT2_IR = 0;
  GPT2_CR = GPT_CR_CLKSRC(1) | GPT_CR_FRR | GPT_CR_ENMOD;
  GPT2_CR |= GPT_CR_EN;
  // Measure how many processor cycles one alarm tick takes (2 ms sample).
  const uint32_t c0 = ARM_DWT_CYCCNT, g0 = GPT2_CNT;
  while (ARM_DWT_CYCCNT - c0 < F_CPU / 500) {}
  const uint32_t c1 = ARM_DWT_CYCCNT, g1 = GPT2_CNT;
  if (g1 != g0) cpt_ = (float)(c1 - c0) / (float)(g1 - g0);
  attachInterruptVector(IRQ_GPT2, GptThunk);
  NVIC_SET_PRIORITY(IRQ_GPT2, kPrioEdgeIrq);
  NVIC_ENABLE_IRQ(IRQ_GPT2);
}

void FASTRUN EdgeTimer::Arm(int64_t t) {
  if (t == INT64_MAX) {
    GPT2_IR = 0;
    armed_ = false;
    return;
  }
  const int64_t now = Time::Now();
  int64_t delta = t - now;
  far_ = delta > kMaxSleep;
  target32_ = (uint32_t)t;
  armed_ = true;
  if (delta <= (int64_t)kLeadCycles) {
    NVIC_SET_PENDING(IRQ_GPT2);
    return;
  }
  if (delta > kMaxSleep) delta = kMaxSleep;
  const uint32_t ticks = (uint32_t)((float)(delta - kLeadCycles) / cpt_);
  // R1: the compare fires only when the counter equals OCR1, and the flag used to be
  // cleared after OCR1 was written, so with one or two ticks left the match could
  // already be over, or be wiped out. Now the flag is cleared first, and if the counter
  // has reached OCR1 by the time the interrupt is enabled, the interrupt is raised at
  // once.
  GPT2_IR = 0;
  GPT2_SR = GPT_SR_OF1;
  const uint32_t ocr = GPT2_CNT + (ticks ? ticks : 1);
  GPT2_OCR1 = ocr;
  GPT2_IR = GPT_IR_OF1IE;
  if ((int32_t)(GPT2_CNT - ocr) >= 0 && !(GPT2_SR & GPT_SR_OF1)) {
    ++missed_;
    NVIC_SET_PENDING(IRQ_GPT2);
  }
}

void EdgeTimer::Kick() { NVIC_SET_PENDING(IRQ_GPT2); }

void FASTRUN EdgeTimer::SpinUntil(int64_t t) {
  const uint32_t t32 = (uint32_t)t;
  lateness_ = (int32_t)(ARM_DWT_CYCCNT - t32);
  while ((int32_t)(t32 - ARM_DWT_CYCCNT) > 0) {}
}

bool EdgeTimer::QuietFor(uint32_t cycles) {
  if (!armed_) return true;
  return EdgeQuiet(ARM_DWT_CYCCNT, target32_, far_, cycles, kLeadCycles);
}

bool EdgeTimer::Overdue() {
  if (!armed_) return false;
  if (!EdgeOverdue(ARM_DWT_CYCCNT, target32_, far_, F_CPU / 100000)) return false;
  ++overdue_;
  return true;
}

void FASTRUN EdgeTimer::Isr() {
  GPT2_SR = GPT_SR_OF1;
  GPT2_IR = 0;
  armed_ = false;
  if (handler_) handler_();
  asm volatile("dsb");
}

}  // namespace tt
