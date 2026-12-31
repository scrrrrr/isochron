// isochron – presets 01–56 (57 and up: test presets of the diagnosis and test builds)
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/presets.h"
#include <stdio.h>
#include <string.h>
#include "engine/mod_runner.h"

namespace tt {

namespace {

void CopyPart(const Settings &from, Settings &to) {
  to.clock = from.clock;
  for (int n = 0; n < kNumOutputs; ++n) to.out[n] = from.out[n];
  for (int n = 0; n < kNumTrigIn; ++n) to.tr_role[n] = from.tr_role[n];
  for (int n = 0; n < kNumCvIn; ++n) to.cv_role[n] = from.cv_role[n];
  to.start_mode = from.start_mode;
  to.rotate_first = from.rotate_first;
  to.rotate_last = from.rotate_last;
  for (int i = 0; i < kNumIntMods; ++i) to.intmod[i] = from.intmod[i];
  for (int i = 0; i < kMaxGlobalRoutes; ++i) to.global[i] = from.global[i];
}

void SetName(PresetRecord &r, const char *name) {
  strncpy(r.name, name, kPresetNameLen);
  r.name[kPresetNameLen] = 0;
}

constexpr uint8_t kUsed = 1, kDeletedMark = 2;

uint16_t RecordCheck(const PresetRecord &r) {
  uint16_t c = SettingsChecksum(r.s);
  for (int i = 0; i < kPresetNameLen; ++i) c = (uint16_t)((c << 3) ^ (c >> 13) ^ (uint8_t)r.name[i]);
  return c;
}

// Division index by label ("x4", "/2" written with the real signs).
int Div(const char *label) { return DivisionIndex(label); }

// Output helpers for the included presets.
void ClockOut(OutputConfig &o, const char *div, int width = 50) {
  o.mode = OutputMode::kClock;
  o.division = Div(div);
  o.shape = WaveShape::kPulse;
  o.width = (uint8_t)width;
}

void EuclidOut(OutputConfig &o, int steps, int hits, int rotate = 0, int ghosts = 0) {
  o.mode = OutputMode::kEuclid;
  o.division = Div("×4");
  o.shape = WaveShape::kPulse;
  o.width = 5;
  o.steps = (uint8_t)steps;
  o.hits = (uint8_t)hits;
  o.rotate = (uint8_t)rotate;
  o.ghosts = (uint8_t)ghosts;
}

void WaveOut(OutputConfig &o, WaveShape shape, const char *div, OutRange range, int width = 50) {
  o.mode = OutputMode::kClock;
  o.shape = shape;
  o.division = Div(div);
  o.range = range;
  o.width = (uint8_t)width;
}

void Connect(Route &r, ModSource source, uint8_t target, int amount, HoldMode hold = HoldMode::kTrack) {
  r.source = source;
  r.kind = TargetKind::kParam;
  r.target = target;
  r.amount = (int8_t)amount;
  r.hold = hold;
}

void ExtClock(Settings &s, int ppqn_index) {
  s.clock.source = ClockSource::kExt;
  s.clock.ppqn_index = (uint8_t)ppqn_index;  // 0 = 1 PPQN, 4 = 24 PPQN
}

}  // namespace

// The 24 included presets, slots 33–56, in four groups of six: Clock 33–38, Rhythm 39–44,
// Modulation 45–50, Groove & Tools 51–56. Each starts from the factory settings (120 BPM,
// A ×1, B ×2, C ×4, D Bar Trigger, TR1 Clock, TR2 Start, TR3 Stop, TR4 Reset) and changes
// only what it names. The included preset page explains each one for the user.
bool FactoryPreset(int slot, PresetRecord &r) {
  r = PresetRecord();
  DefaultSettings(r.s);
  Settings &s = r.s;
  OutputConfig *o = s.out;
  switch (slot - kUserPresetSlots) {
    // ---- Clock
    case 1:  // exactly the factory settings: the values Master Clock Mode starts with
      SetName(r, "Master Clock");
      break;
    case 2:
      SetName(r, "Clk Divider");
      ClockOut(o[0], "×1");
      ClockOut(o[1], "÷2");
      ClockOut(o[2], "÷4");
      ClockOut(o[3], "÷8");
      break;
    case 3:
      SetName(r, "Polyrhythms");
      ClockOut(o[0], "×2", 10);
      ClockOut(o[1], "×3", 10);
      ClockOut(o[2], "×4", 10);
      ClockOut(o[3], "×5", 10);
      break;
    case 4:
      SetName(r, "Trplts & Dot");
      ClockOut(o[0], "×1");
      ClockOut(o[1], "×3");
      ClockOut(o[2], "×3/2");
      ClockOut(o[3], "×4/3");
      break;
    case 5:  // the factory outputs, following 24 PPQN at TR1
      SetName(r, "Ext 24 PPQN");
      ExtClock(s, 4);
      break;
    case 6:
      SetName(r, "Ext Multiply");
      ExtClock(s, 0);
      ClockOut(o[0], "×1");
      ClockOut(o[1], "×2");
      ClockOut(o[2], "×4");
      ClockOut(o[3], "×8");
      break;

    // ---- Rhythm
    case 7:
      SetName(r, "Euclid Rhytm");
      EuclidOut(o[0], 8, 3);
      EuclidOut(o[1], 16, 5, 2);
      EuclidOut(o[2], 12, 5, 1);
      EuclidOut(o[3], 16, 7, 3);
      break;
    case 8:
      SetName(r, "Random Trigs");
      for (int n = 0; n < kNumOutputs; ++n) ClockOut(o[n], "×4", 5);
      o[0].probability = 25;
      o[1].probability = 50;
      o[2].probability = 75;
      break;
    case 9:
      SetName(r, "Ratchets");
      for (int n = 0; n < kNumOutputs; ++n) {
        ClockOut(o[n], "×1", 15);
        o[n].spacing = 100;
      }
      o[0].ratchet = 2;
      o[1].ratchet = 3;
      o[2].ratchet = 4;
      o[3].ratchet = 8;
      break;
    case 10:
      SetName(r, "Ghost Hats");
      EuclidOut(o[0], 16, 4, 2);
      EuclidOut(o[1], 16, 8, 0, 2);
      EuclidOut(o[2], 8, 3, 0, 2);
      EuclidOut(o[3], 16, 5, 1, 3);
      break;
    case 11:  // slow internal modulators change Hits and Rotate, at the start of a bar
      SetName(r, "Evolvng Rhtm");
      s.intmod[0] = {IntModType::kTriangle, 7, 0, 0};
      s.intmod[1] = {IntModType::kSteppedRandom, 3, 0, 0};
      s.intmod[2] = {IntModType::kSine, 9, 0, 0};
      EuclidOut(o[0], 16, 4);
      EuclidOut(o[1], 16, 5);
      EuclidOut(o[2], 8, 3, 4);
      EuclidOut(o[3], 16, 7);
      Connect(o[1].mod[0], ModSource::kInt1, (uint8_t)OutputParam::kHits, 7, HoldMode::kBar);
      Connect(o[2].mod[0], ModSource::kInt2, (uint8_t)OutputParam::kRotate, 10, HoldMode::kBar);
      Connect(o[3].mod[0], ModSource::kInt3, (uint8_t)OutputParam::kHits, 10, HoldMode::kBar);
      break;
    case 12: {
      // A techno pattern at 138 BPM after Jeff Mills, one step sequencer per instrument:
      // A Kick, B Open Hat, C Ride, D Clap; 16 semiquaver steps, straight.
      SetName(r, "Detroit 138");
      s.clock.bpm = 138;
      static constexpr uint32_t kPatterns[kNumOutputs] = {
          0x1111u,  // Kick      1 5 9 13
          0x4444u,  // Open Hat  3 7 11 15
          0x5555u,  // Ride      1 3 5 7 9 11 13 15
          0x1010u,  // Clap      5 13
      };
      for (int n = 0; n < kNumOutputs; ++n) {
        ClockOut(o[n], "×4", 5);
        o[n].mode = OutputMode::kStep;
        o[n].steps = 16;
        o[n].pattern = kPatterns[n];
      }
      break;
    }

    // ---- Modulation
    case 13:
      SetName(r, "Quad LFO");
      WaveOut(o[0], WaveShape::kSine, "÷4", OutRange::kPm3);
      WaveOut(o[1], WaveShape::kTriangle, "÷8", OutRange::kPm3);
      WaveOut(o[2], WaveShape::kTrapezoid, "÷16", OutRange::kPm3, 30);
      WaveOut(o[3], WaveShape::kExpEnv, "÷32", OutRange::k0to5, 70);
      break;
    case 14:
      SetName(r, "Slow LFOs");
      WaveOut(o[0], WaveShape::kSine, "÷4", OutRange::kPm3);
      WaveOut(o[1], WaveShape::kSine, "÷8", OutRange::kPm3);
      WaveOut(o[2], WaveShape::kSine, "÷16", OutRange::kPm3);
      WaveOut(o[3], WaveShape::kSine, "÷32", OutRange::kPm3);
      break;
    case 15:
      SetName(r, "Random CV");
      WaveOut(o[0], WaveShape::kSampleHold, "×2", OutRange::kPm3);
      WaveOut(o[1], WaveShape::kSampleHold, "÷4", OutRange::kPm3);
      WaveOut(o[2], WaveShape::kSmoothRandom, "÷8", OutRange::kPm3);
      WaveOut(o[3], WaveShape::kSmoothRandom, "÷32", OutRange::kPm3);
      o[2].smooth = 100;
      o[3].smooth = 100;
      break;
    case 16:
      SetName(r, "Quadrature");
      for (int n = 0; n < kNumOutputs; ++n) {
        WaveOut(o[n], WaveShape::kSine, "÷4", OutRange::kPm3);
        o[n].phase = (uint8_t)(25 * n);
      }
      break;
    case 17:
      SetName(r, "Envelopes");
      WaveOut(o[0], WaveShape::kExpEnv, "×4", OutRange::k0to5, 40);
      WaveOut(o[1], WaveShape::kExpEnv, "×2", OutRange::k0to5, 70);
      WaveOut(o[2], WaveShape::kLogEnv, "×1", OutRange::k0to5, 80);
      WaveOut(o[3], WaveShape::kTriangle, "÷4", OutRange::k0to5, 15);
      break;
    case 18:  // two voices: pitch on A and C (1 V per octave), gates with rests on B and D
      SetName(r, "Quant Random");
      WaveOut(o[0], WaveShape::kSampleHold, "×1", OutRange::k0to5);
      WaveOut(o[2], WaveShape::kSampleHold, "×2", OutRange::k0to5);
      o[0].level = 40;
      o[2].level = 20;
      o[2].offset = 40;
      for (int n = 0; n < kNumOutputs; n += 2) {
        o[n].scale = 7;
        o[n].root = 0;
      }
      ClockOut(o[1], "×1");
      ClockOut(o[3], "×2");
      o[1].probability = 75;
      o[3].probability = 75;
      break;

    // ---- Groove & Tools
    case 19:
      SetName(r, "Shuffle");
      s.clock.swing = kSwingTriplet;
      for (int n = 0; n < 3; ++n) o[n].width = 10;
      break;
    case 20:
      SetName(r, "Humanised");
      for (int n = 0; n < kNumOutputs; ++n) ClockOut(o[n], "×4", 5);
      // B and C: one musician (Cohesion 100 %), D on its own (0 %), all with the same amount
      for (int n = 1; n < kNumOutputs; ++n) o[n].humanise = 25;
      o[1].cohesion = 100;
      o[2].cohesion = 100;
      break;
    case 21:
      SetName(r, "Transport");
      ClockOut(o[0], "×4");
      o[1].mode = OutputMode::kStart;
      o[2].mode = OutputMode::kStop;
      o[3].mode = OutputMode::kGate;
      break;
    case 22:  // gates high for 1, 2, 4 and 8 bars, then low as long
      SetName(r, "Arrangement");
      ClockOut(o[0], "÷8");
      ClockOut(o[1], "÷16");
      ClockOut(o[2], "÷32");
      ClockOut(o[3], "÷64");
      break;
    case 23: {  // TR3 and TR4 trigger tempo-synced envelopes (the only preset with other roles)
      SetName(r, "Trig to Env");
      s.tr_role[2] = InputRole::kMod;
      s.tr_role[3] = InputRole::kMod;
      static constexpr WaveShape kShape[kNumOutputs] = {WaveShape::kExpEnv, WaveShape::kLogEnv, WaveShape::kExpEnv,
                                                        WaveShape::kTriangle};
      static constexpr uint8_t kLength[kNumOutputs] = {4, 3, 5, 4};
      for (int n = 0; n < kNumOutputs; ++n) {
        o[n].mode = OutputMode::kTrigger;
        o[n].trig_source = n < 2 ? 2 : 3;
        o[n].trig_length = kLength[n];
        o[n].shape = kShape[n];
        o[n].width = 50;
      }
      break;
    }
    case 24:  // a playable clock: tempo, swing, density and a rhythm under CV control
      SetName(r, "CV Control");
      ClockOut(o[0], "×1");
      ClockOut(o[1], "×4");
      EuclidOut(o[2], 16, 5);
      Connect(s.global[0], ModSource::kCv1, (uint8_t)GlobalParam::kBpm, 100);
      Connect(s.global[1], ModSource::kCv2, (uint8_t)GlobalParam::kSwing, 100);
      Connect(s.global[2], ModSource::kCv3, (uint8_t)GlobalParam::kDensity, 50);
      Connect(o[2].mod[0], ModSource::kCv4, (uint8_t)OutputParam::kHits, 35);
      break;
    default:
      return false;  // empty included slot
  }
  r.magic = kPresetMagic;
  r.used = 1;
  r.check = RecordCheck(r);
  return true;
}

void SealRecord(PresetRecord &r) {
  r.magic = kPresetMagic;
  r.check = RecordCheck(r);
}

bool RecordValid(const PresetRecord &r) {
  return r.magic == kPresetMagic && (r.used == kUsed || r.used == kDeletedMark) && r.check == RecordCheck(r);
}

void PresetStore::Begin(PresetBackend *backend) {
  backend_ = backend;
  pending_ = 0;
  for (int i = 0; i < kUserPresetSlots; ++i) {
    PresetRecord &r = user_[i];
    if (!backend_ || !backend_->Read(i + 1, r) || !RecordValid(r)) {
      r = PresetRecord();  // empty (or written by an incompatible version)
      continue;
    }
    r.name[kPresetNameLen] = 0;
    Sanitise(r.s);
  }
}

bool PresetStore::Has(int slot) const {
  if (slot < 1 || slot > kPresetSlots) return false;
  if (IsFactory(slot)) {
    PresetRecord r;
    return FactoryPreset(slot, r);
  }
  return user_[slot - 1].used == kUsed;
}

bool PresetStore::Deleted(int slot) const {
  return slot >= 1 && slot <= kUserPresetSlots && user_[slot - 1].used == kDeletedMark;
}

const char *PresetStore::Name(int slot) const {
  if (slot < 1 || slot > kPresetSlots) return "";
  if (IsFactory(slot)) {
    static PresetRecord r;  // the display asks one name at a time
    return FactoryPreset(slot, r) ? r.name : "";
  }
  return user_[slot - 1].used == kUsed ? user_[slot - 1].name : "";
}

bool PresetStore::Load(int slot, Settings &target) const {
  if (!Has(slot)) return false;
  if (IsFactory(slot)) {
    PresetRecord r;
    FactoryPreset(slot, r);
    CopyPart(r.s, target);
  } else {
    CopyPart(user_[slot - 1].s, target);
  }
  return true;
}

bool PresetStore::Save(int slot, const Settings &s, const char *name, bool may_write) {
  if (slot < 1 || slot > kUserPresetSlots) return false;
  PresetRecord &r = user_[slot - 1];
  r = PresetRecord();
  DefaultSettings(r.s);
  CopyPart(s, r.s);
  SetName(r, name);
  r.magic = kPresetMagic;
  r.used = kUsed;
  r.check = RecordCheck(r);
  pending_ |= 1ull << (slot - 1);
  if (may_write) Flush();
  return true;
}

bool PresetStore::Rename(int slot, const char *name, bool may_write) {
  if (slot < 1 || slot > kUserPresetSlots || user_[slot - 1].used != kUsed) return false;
  PresetRecord &r = user_[slot - 1];
  memset(r.name, 0, sizeof(r.name));
  SetName(r, name);
  r.check = RecordCheck(r);
  pending_ |= 1ull << (slot - 1);
  if (may_write) Flush();
  return true;
}

bool PresetStore::Swap(int a, int b, bool may_write) {
  if (a < 1 || a > kUserPresetSlots || b < 1 || b > kUserPresetSlots || a == b) return false;
  // A deleted preset counts as empty here and is gone for good afterwards.
  if (user_[a - 1].used == kDeletedMark) user_[a - 1] = PresetRecord();
  if (user_[b - 1].used == kDeletedMark) user_[b - 1] = PresetRecord();
  const PresetRecord t = user_[a - 1];
  user_[a - 1] = user_[b - 1];
  user_[b - 1] = t;
  pending_ |= (1ull << (a - 1)) | (1ull << (b - 1));
  if (may_write) Flush();
  return true;
}

bool PresetStore::Delete(int slot, bool may_write) {
  if (slot < 1 || slot > kUserPresetSlots || user_[slot - 1].used != kUsed) return false;
  user_[slot - 1].used = kDeletedMark;
  pending_ |= 1ull << (slot - 1);
  if (may_write) Flush();
  return true;
}

bool PresetStore::Undelete(int slot, bool may_write) {
  if (!Deleted(slot)) return false;
  user_[slot - 1].used = kUsed;
  pending_ |= 1ull << (slot - 1);
  if (may_write) Flush();
  return true;
}

const char kNameChars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789!@#$%^&*()-+=/.";
const int kNumNameChars = sizeof(kNameChars) - 1;

bool PresetStore::Erase(int slot, bool may_write) {
  if (slot < 1 || slot > kUserPresetSlots) return false;
  user_[slot - 1] = PresetRecord();
  pending_ |= 1ull << (slot - 1);
  if (may_write) Flush();
  return true;
}

void PresetStore::ReplaceAll(const PresetRecord *recs, bool may_write) {
  for (int i = 0; i < kUserPresetSlots; ++i) {
    PresetRecord &r = user_[i];
    if (&r != &recs[i]) r = recs[i];
    if (r.used == kUsed || r.used == kDeletedMark) {
      r.magic = kPresetMagic;
      r.check = RecordCheck(r);
    }
    pending_ |= 1ull << i;
  }
  if (may_write) Flush();
}

void PresetStore::Flush() {
  if (!pending_) return;
  // Without a backend (the flash could not be used) nothing is kept over switching off:
  // that counts as a failed write, so the screen says "Not stored" and not "Saved".
  if (!backend_ || !backend_->WriteMany(user_, pending_)) ++write_errors_;
  pending_ = 0;
}

bool SamePreset(const Settings &a, const Settings &b) {
  if (memcmp(&a.clock, &b.clock, sizeof(a.clock)) != 0) return false;
  for (int n = 0; n < kNumOutputs; ++n) {
    if (a.out[n] != b.out[n]) return false;
    if (!SameRoutes(a.out[n], b.out[n])) return false;
  }
  for (int n = 0; n < kNumTrigIn; ++n) if (a.tr_role[n] != b.tr_role[n]) return false;
  for (int n = 0; n < kNumCvIn; ++n) if (a.cv_role[n] != b.cv_role[n]) return false;
  if (memcmp(a.intmod, b.intmod, sizeof(a.intmod)) != 0) return false;
  for (int i = 0; i < kMaxGlobalRoutes; ++i) {
    const Route &x = a.global[i], &y = b.global[i];
    if (x.source != y.source) return false;
    if (x.source != ModSource::kOff && (x.target != y.target || x.amount != y.amount || x.offset != y.offset ||
                                        x.hold != y.hold || x.slew_ms != y.slew_ms))
      return false;
  }
  return a.start_mode == b.start_mode && a.rotate_first == b.rotate_first && a.rotate_last == b.rotate_last;
}

void AutoPresetName(const Settings &s, char *buf, int size) {
  if (s.clock.source == ClockSource::kExt) snprintf(buf, size, "Ext clock");
  else snprintf(buf, size, "%d BPM", s.clock.bpm);
}

}  // namespace tt
