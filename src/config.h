// isochron – basic firmware settings
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Fixed numbers used throughout: firmware timing,
// factory settings of the inputs, bar length and number of jacks.
// You really don't want to touch or (gasp) change this. Trust me.
#pragma once
#include <stdint.h>

// Large buffers that may live in the Teensy's second RAM (RAM2, not cleared at start).
#if defined(__IMXRT1062__)
#define TT_BIGMEM __attribute__((section(".dmabuffers"), used))
#else
#define TT_BIGMEM
#endif

#ifndef TT_VERSION
#define TT_VERSION "dev"
#endif
// The version as shown (start screen, About).
#define TT_VERSION_SHOWN TT_VERSION

namespace tt {

// How many times per second the outputs, display and inputs are serviced.
static constexpr uint32_t kCoreIsrHz      = 16666;
static constexpr uint32_t kCoreIsrPeriodUs = 1000000UL / kCoreIsrHz;
static constexpr uint32_t kUiIsrPeriodUs   = 1000;

// Order when several things happen at once: triggers first.
static constexpr int kPrioEdgeIrq  = 16;  // exact output edges: above everything
static constexpr int kPrioTrigIrq  = 32;
static constexpr int kPrioSpiIrq   = 48;
static constexpr int kPrioCoreIsr  = 80;
static constexpr int kPrioUiIsr    = 128;

static constexpr uint32_t kSpiClockHz = 24000000;

// How often a piece of the display is sent (1 = on every pass).
static constexpr uint8_t kDisplayTickDivider = 1;

// Restore Defaults: hold the left encoder this long at power-on.
// The calibration is always kept.
static constexpr uint32_t kFactoryResetHoldMs = 3000;

// Beats per bar (System › Clock › Bar).
static constexpr int kMinBeatsPerBar = 1;
static constexpr int kMaxBeatsPerBar = 16;
static constexpr int kDefaultBeatsPerBar = 4;

// Role of an input (System › Inputs). Rule for the inputs: TR1–TR4 take the time-critical
// signals (Clock) and the switching signals; CV1–CV4 are analogue inputs for modulation
// and can also take every switching signal (no Clock), from 1.5 V. kMod is shown as
// "Local" at a TR input (no global job, there for the trigger actions of the outputs) and
// as "Mod" at a CV input. Every input stays a modulation source whatever its role.
enum class InputRole : uint8_t {
  kClock, kStart, kStop, kReset, kRotate, kTap, kPresetUp, kPresetDown, kMod,
};
// How the Start input responds (System › Inputs › Start Mode).
enum class StartMode : uint8_t {
  kGate,
  kTrigger,
};
// Factory setting: TR1 Clock, TR2 Start, TR3 Stop, TR4 Reset, CV1–4 Mod.
// Buttons and inputs have equal rights; the most recent event wins.
static constexpr InputRole kDefaultTrRole[4] = {InputRole::kClock, InputRole::kStart,
                                                InputRole::kStop, InputRole::kReset};
static constexpr InputRole kDefaultCvRole[4] = {InputRole::kMod, InputRole::kMod,
                                                InputRole::kMod, InputRole::kMod};
static constexpr StartMode kDefaultStartMode = StartMode::kTrigger;

// What starts playback with an external clock (System › Clock › Ext Start).
enum class ExtStart : uint8_t {
  kAuto,    // starts after 2 clock pulses, stops when the pulses stop
  kManual,  // waits for Start/Stop from the buttons or inputs
};
static constexpr ExtStart kDefaultExtStart = ExtStart::kAuto;
// Start and stop pulses at an output: Width sets the length, default 10 ms.
static constexpr int kDefaultStartStopWidth      = 10;

// Number of jacks.
static constexpr int kNumOutputs = 4;
static constexpr int kNumCvIn    = 4;
static constexpr int kNumTrigIn  = 4;

}
