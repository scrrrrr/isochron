// isochron – measuring the CV inputs
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Derived from Phazerville OC_ADC.cpp (Init_Teensy4_builtin_ADC, Scan_DMA),
// (C) Paul Stoffregen, Nicholas J. Michalek; O_C OC_ADC (C) Patrick Dowling,
// Max Stadler. Modified for isochron.
#include "hal/adc.h"
#include <Arduino.h>
#include <DMAChannel.h>
#include "hal/calibration.h"
#include "hal/pins.h"

extern "C" void xbar_connect(unsigned int input, unsigned int output);

namespace tt {

volatile uint32_t Adc::raw_[4];
volatile uint32_t Adc::smoothed_[4];
volatile uint32_t Adc::scans_ = 0;

namespace {

constexpr float kSampleRate = 66000.0f;
constexpr int kBufferLen = 32;

struct Frame {
  uint16_t adc[4];
};
DMAMEM __attribute__((aligned(32))) Frame buffer[kBufferLen];
DMAChannel dma(false);

uint8_t Adc2Channel(uint8_t pin) {
  switch (pin) {
    case 17: return 11;
    case 18: return 6;
    case 19: return 5;
    case 20: return 15;
    default: return 0;
  }
}

}

void Adc::Init(bool flip) {
  const uint8_t *p = flip ? pins::kCvFlip : pins::kCv;
  const uint16_t start = (uint16_t)Calibration::data().adc_offset[0];
  for (int i = 0; i < 4; ++i) {
    pinMode(p[i], INPUT_DISABLE);
    raw_[i] = smoothed_[i] = (uint32_t)start << kSmoothBits;
  }

  const int comp1 = (int)(((float)F_BUS_ACTUAL) / kSampleRate / 2.0f + 0.5f);
  TMR4_ENBL &= ~(1 << 3);
  TMR4_SCTRL3 = TMR_SCTRL_OEN | TMR_SCTRL_FORCE;
  TMR4_CSCTRL3 = TMR_CSCTRL_CL1(1) | TMR_CSCTRL_TCF1EN;
  TMR4_CNTR3 = 0;
  TMR4_LOAD3 = 0;
  TMR4_COMP13 = comp1;
  TMR4_CMPLD13 = comp1;
  TMR4_CTRL3 = TMR_CTRL_CM(1) | TMR_CTRL_PCS(8) | TMR_CTRL_LENGTH | TMR_CTRL_OUTMODE(3);
  TMR4_DMA3 = TMR_DMA_CMPLD1DE;
  TMR4_CNTR3 = 0;
  TMR4_ENBL |= (1 << 3);

  const int trigger = 4;
  CCM_CCGR2 |= CCM_CCGR2_XBAR1(CCM_CCGR_ON);
  xbar_connect(XBARA1_IN_QTIMER4_TIMER3, XBARA1_OUT_ADC_ETC_TRIG00 + trigger);

  if (ADC_ETC_CTRL & (ADC_ETC_CTRL_SOFTRST | ADC_ETC_CTRL_TSC_BYPASS)) {
    ADC_ETC_CTRL = 0;
    ADC_ETC_CTRL = 0;
  }
  ADC_ETC_CTRL |= ADC_ETC_CTRL_TRIG_ENABLE(1 << trigger) | ADC_ETC_CTRL_DMA_MODE_SEL;
  ADC_ETC_DMA_CTRL |= ADC_ETC_DMA_CTRL_TRIQ_ENABLE(trigger);

  IMXRT_ADC_ETC.TRIG[trigger].CTRL =
      ADC_ETC_TRIG_CTRL_TRIG_CHAIN(4 - 1) | ADC_ETC_TRIG_CTRL_TRIG_PRIORITY(7);
  IMXRT_ADC_ETC.TRIG[trigger].CHAIN_1_0 =
      ADC_ETC_TRIG_CHAIN_HWTS0(1) | ADC_ETC_TRIG_CHAIN_HWTS1(1) |
      ADC_ETC_TRIG_CHAIN_CSEL0(Adc2Channel(p[0])) | ADC_ETC_TRIG_CHAIN_B2B0 |
      ADC_ETC_TRIG_CHAIN_CSEL1(Adc2Channel(p[1])) | ADC_ETC_TRIG_CHAIN_B2B1;
  IMXRT_ADC_ETC.TRIG[trigger].CHAIN_3_2 =
      ADC_ETC_TRIG_CHAIN_HWTS0(1) | ADC_ETC_TRIG_CHAIN_HWTS1(1) |
      ADC_ETC_TRIG_CHAIN_CSEL0(Adc2Channel(p[2])) | ADC_ETC_TRIG_CHAIN_B2B0 |
      ADC_ETC_TRIG_CHAIN_CSEL1(Adc2Channel(p[3])) | ADC_ETC_TRIG_CHAIN_B2B1;

  uint32_t cfg = ADC_CFG_ADTRG;
  cfg |= ADC_CFG_MODE(2);
  cfg |= ADC_CFG_AVGS(0);
  cfg |= ADC_CFG_ADSTS(2);
  cfg |= ADC_CFG_ADHSC;
  cfg |= ADC_CFG_ADICLK(0);
  cfg |= ADC_CFG_ADIV(2);
  ADC2_CFG = cfg;
  ADC2_GC |= ADC_GC_AVGE;
  ADC2_HC0 = ADC_HC_ADCH(16);

  dma.begin();
  dma.TCD->SADDR = &(IMXRT_ADC_ETC.TRIG[4].RESULT_1_0);
  dma.TCD->SOFF = 4;
  dma.TCD->ATTR = DMA_TCD_ATTR_SSIZE(2) | DMA_TCD_ATTR_DSIZE(2);
  dma.TCD->NBYTES_MLNO = DMA_TCD_NBYTES_MLOFFYES_NBYTES(8) | DMA_TCD_NBYTES_SMLOE |
                         DMA_TCD_NBYTES_MLOFFYES_MLOFF(-8);
  dma.TCD->SLAST = -8;
  dma.TCD->DADDR = buffer;
  dma.TCD->DOFF = 4;
  dma.TCD->CITER_ELINKNO = sizeof(buffer) / 8;
  dma.TCD->DLASTSGA = -(int32_t)sizeof(buffer);
  dma.TCD->BITER_ELINKNO = sizeof(buffer) / 8;
  dma.TCD->CSR = 0;
  dma.triggerAtHardwareEvent(DMAMUX_SOURCE_ADC_ETC);
  dma.enable();
}

void FASTRUN Adc::Update(int ch, uint32_t value16) {
  uint32_t v = (value16 >> (16 - kResolution)) << kSmoothBits;
  raw_[ch] = v;
  // Smooth slightly: the new value counts one quarter, the old one three quarters.
  smoothed_[ch] = (smoothed_[ch] * (kSmoothing - 1) + v) / kSmoothing;
}

void FASTRUN Adc::Scan() {
  // Only evaluate every third heartbeat, about 5,500 times per second.
  static int ratelimit = 0;
  if (++ratelimit < 3) return;
  ratelimit = 0;

  static int old_idx = 0;
  const Frame *p = (const Frame *)dma.TCD->DADDR;
  arm_dcache_delete(buffer, sizeof(buffer));

  // How many new readings have arrived since last time?
  const int idx = p - buffer;
  int count = idx - old_idx;
  if (count < 0) count += kBufferLen;
  if (!count) return;

  // Average the new readings; this reduces noise.
  uint32_t sum[4] = {0, 0, 0, 0};
  for (int i = 0; i < count; ++i) {
    const Frame &f = buffer[(old_idx + i) % kBufferLen];
    sum[0] += f.adc[0];
    sum[1] += f.adc[1];
    sum[2] += f.adc[2];
    sum[3] += f.adc[3];
  }
  for (int ch = 0; ch < 4; ++ch) Update(ch, sum[ch] * 16 / count);
  old_idx = idx;
  ++scans_;
}

int32_t Adc::value(int ch) {
  return (int32_t)Calibration::data().adc_offset[ch] - (int32_t)(smoothed_[ch] >> kSmoothBits);
}

int32_t Adc::value_fast(int ch) {
  return (int32_t)Calibration::data().adc_offset[ch] - (int32_t)(raw_[ch] >> kSmoothBits);
}

float Adc::volts(int ch) {
  return Calibration::AdcToVolts(ch, value(ch));
}

}
