// isochron – the three functions: Full, Master Clock and BPM Monitor
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// System › Function chooses what isochron is. Full is everything. Master Clock is a
// reduced, simple clock: its settings are kept apart from the Current State of Full, as a
// hidden preset ("00") made of included preset 33 and the few values its menu shows, so the
// values it hides always stay neutral. BPM Monitor measures the tempo at one TR input and
// plays nothing.
#pragma once
#include <stdint.h>
#include "engine/settings.h"

namespace tt {

enum class Function : uint8_t { kFull, kMasterClock, kBpmMonitor };
static constexpr int kNumFunctions = 3;
inline Function FunctionOf(const SetupPrefs &p) { return (Function)(p.function < kNumFunctions ? p.function : 0); }

// What Master Clock keeps of the settings: the values its menu shows.
struct MasterClockState {
  ClockSettings clock;
  InputRole tr_role[kNumTrigIn];
  StartMode start_mode;
  uint8_t reserved = 0;
  struct Out {
    OutputMode mode;
    uint8_t division, phase, width, pulse_ms, swing, humanise;
    uint8_t mute;
  } out[kNumOutputs];
};

// Stored byte by byte with a checksum: no padding bytes whose contents are left to chance.
static_assert(sizeof(MasterClockState) == sizeof(ClockSettings) + kNumTrigIn + 2 + kNumOutputs * 8,
              "MasterClockState has padding: add an explicit reserved field");

// Output modes and input roles that Master Clock offers, in menu order.
static constexpr OutputMode kMasterModes[] = {OutputMode::kClock, OutputMode::kBarTrigger, OutputMode::kGate,
                                              OutputMode::kStart, OutputMode::kStop,       OutputMode::kOff};
static constexpr int kNumMasterModes = 6;
static constexpr InputRole kMasterRoles[] = {InputRole::kClock, InputRole::kStart, InputRole::kStop,
                                             InputRole::kReset, InputRole::kTap};
static constexpr int kNumMasterRoles = 5;
bool MasterModeAllowed(OutputMode m);
bool MasterRoleAllowed(InputRole r);

// The settings of Master Clock after Restore Defaults: included preset 33.
void MasterClockDefaults(MasterClockState &m);
// Takes the shown values out of the settings.
void MasterTake(const Settings &s, MasterClockState &m);
// Settings for Master Clock: included preset 33 with the shown values of m; keeps s.setup.
void MasterApply(const MasterClockState &m, Settings &s);
// Settings while BPM Monitor measures: every output off, no input role, no modulation;
// keeps s.setup. Never saved.
void MonitorSettings(Settings &s);

}  // namespace tt
