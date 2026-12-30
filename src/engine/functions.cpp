// isochron – the three functions: Full, Master Clock and BPM Monitor
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/functions.h"
#include "engine/presets.h"

namespace tt {

bool MasterModeAllowed(OutputMode m) {
  for (OutputMode x : kMasterModes)
    if (x == m) return true;
  return false;
}

bool MasterRoleAllowed(InputRole r) {
  for (InputRole x : kMasterRoles)
    if (x == r) return true;
  return false;
}

void MasterTake(const Settings &s, MasterClockState &m) {
  m = MasterClockState();
  m.clock = s.clock;
  for (int i = 0; i < kNumTrigIn; ++i) m.tr_role[i] = s.tr_role[i];
  m.start_mode = s.start_mode;
  for (int n = 0; n < kNumOutputs; ++n) {
    const OutputConfig &o = s.out[n];
    m.out[n] = {o.mode, o.division, o.phase, o.width, o.pulse_ms, o.swing, o.humanise, (uint8_t)o.mute};
  }
}

void MasterClockDefaults(MasterClockState &m) {
  PresetRecord r;
  FactoryPreset(kUserPresetSlots + 1, r);
  MasterTake(r.s, m);
}

void MasterApply(const MasterClockState &m, Settings &s) {
  const SetupPrefs keep = s.setup;
  PresetRecord r;
  FactoryPreset(kUserPresetSlots + 1, r);
  s = r.s;
  s.setup = keep;
  s.clock = m.clock;
  for (int i = 0; i < kNumTrigIn; ++i) s.tr_role[i] = MasterRoleAllowed(m.tr_role[i]) ? m.tr_role[i] : s.tr_role[i];
  s.start_mode = m.start_mode;
  for (int n = 0; n < kNumOutputs; ++n) {
    OutputConfig &o = s.out[n];
    const MasterClockState::Out &x = m.out[n];
    if (MasterModeAllowed(x.mode)) o.mode = x.mode;
    o.division = x.division;
    o.phase = x.phase;
    o.width = x.width;
    o.pulse_ms = x.pulse_ms;
    o.swing = x.swing;
    o.humanise = x.humanise;
    o.mute = x.mute != 0;
  }
  Sanitise(s);
}

void MonitorSettings(Settings &s) {
  const SetupPrefs keep = s.setup;
  DefaultSettings(s);
  s.setup = keep;
  for (OutputConfig &o : s.out) o.mode = OutputMode::kOff;
  for (InputRole &r : s.tr_role) r = InputRole::kMod;  // "Local": no global job
  for (InputRole &r : s.cv_role) r = InputRole::kMod;
}

}  // namespace tt
