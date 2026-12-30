// isochron – everything that is kept when the module is switched off
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// One set of settings: the clock, the four outputs, the input roles and the Setup
// preferences. They are written to the Teensy's memory only while the clock is not
// running (requirement R1: a flash write stops the processor for up to 34 ms).
#pragma once
#include "engine/int_mod.h"
#include <stdint.h>
#include "config.h"
#include "engine/clock.h"
#include "engine/engine.h"

namespace tt {

// Screen Saver: minutes without a touch (or an external start or stop) before the display
// goes dark and shows Beat Scan.
static constexpr uint8_t kSaverMinutes[] = {10, 20, 30, 40, 50, 60};
static constexpr int kNumSaverSteps = 6;
static constexpr int kDefaultSaverStep = 2;  // 30 min
// How long a press must be to count as a long press: 500 ms, no longer in the menu;
// the table stays for stored settings and the System JSON.
static constexpr uint16_t kHoldMs[] = {300, 400, 500, 600, 800, 1000};
static constexpr int kNumHoldSteps = 6;
static constexpr int kDefaultHoldStep = 2;  // 500 ms
// Setup › Contrast in steps of 10 %.
static constexpr int kDefaultContrast = 80;  // %
static constexpr int kDefaultMonContrast = 60;  // BPM Monitor's own, %
// Contrast: 10 to 100 % in tens.
inline bool ContrastValid(int v) { return v >= 10 && v <= 100 && v % 10 == 0; }
inline int StepContrast(int v, int d) {
  int r = v + 10 * d;
  return r < 10 ? 10 : r > 100 ? 100 : r;
}

// Input roles offered, in menu order. Preset + / Preset − are no longer offered:
// stored ones become Local / Mod Input (Sanitise), so the enum values keep their meaning.
static constexpr InputRole kV01Roles[] = {InputRole::kClock, InputRole::kStart,  InputRole::kStop,
                                          InputRole::kReset, InputRole::kRotate, InputRole::kTap,
                                          InputRole::kMod};
static constexpr int kNumV01Roles = 7;
// Roles of a CV input: every switching role, no Clock.
static constexpr InputRole kCvRoles[] = {InputRole::kStart, InputRole::kStop, InputRole::kReset,
                                         InputRole::kRotate, InputRole::kTap, InputRole::kMod};
static constexpr int kNumCvRoles = 6;

// Auto Close range in seconds; 0 = Off.
constexpr int kMinCloseS = 2;
constexpr int kMaxCloseS = 20;

struct SetupPrefs {
  uint8_t contrast = kDefaultContrast;  // %
  uint8_t saver_step = kDefaultSaverStep;  // Screen Saver, index into kSaverMinutes
  uint8_t reserved_off = 0;                // was Screen Off; 0
  uint8_t hold_step = kDefaultHoldStep;
  uint8_t encoder_reversed = 0;         // 0 = normal, 1 = both reversed
  uint8_t output_fill = 1;              // Animate Output: shapes fill with the output level (the monitor always does)
  uint8_t close_s = 10;                 // Auto Close: System and Output lists close after this many s without a touch (2–20), 0 = never
  uint8_t push_bpm = 0;                 // Push&Turn for BPM: 1 = the tempo changes only while the left encoder is held (factory No)
  // System › Scales: three scales of your own for the Quantiser, bit 0 = root; kept like
  // the other preferences, not in presets. Empty from the factory.
  uint16_t user_scale[3] = {0, 0, 0};
  // System › Function: 0 Full, 1 Master Clock, 2 BPM Monitor (see functions.h).
  uint8_t function = 0;
  // BPM Monitor: the input it measures (0–3 = TR1–TR4), its PPQN (index into
  // kExtPpqnValues), and its own Contrast and Screen Saver.
  uint8_t mon_input = 0;
  uint8_t mon_ppqn = 4;
  uint8_t mon_contrast = kDefaultMonContrast;
  uint8_t mon_saver = kDefaultSaverStep;
  uint8_t reserved_mon = 0;  // was its Screen Off; 0
  // Output "LEDs" of Master Clock, its own (Full has output_fill): Off from the factory, so
  // the simple clock stays calm.
  uint8_t master_fill = 0;
  uint8_t reserved_fn = 0;  // keeps Settings free of padding; 0
};

struct Settings {
  ClockSettings clock;
  uint16_t reserved0 = 0;
  OutputConfig out[kNumOutputs];
  InputRole tr_role[kNumTrigIn] = {kDefaultTrRole[0], kDefaultTrRole[1], kDefaultTrRole[2],
                                   kDefaultTrRole[3]};
  InputRole cv_role[kNumCvIn] = {kDefaultCvRole[0], kDefaultCvRole[1], kDefaultCvRole[2],
                                 kDefaultCvRole[3]};
  StartMode start_mode = kDefaultStartMode;
  // System › Rotate: the outputs (0–3 = A–D) that a Rotate input moves round.
  uint8_t rotate_first = 0, rotate_last = kNumOutputs - 1;
  // System › Modulators: Int 1–4, sources for the connections.
  IntModConfig intmod[kNumIntMods];
  uint8_t reserved1 = 0;
  // System › Modulation: eight connections for the whole module.
  Route global[kMaxGlobalRoutes];
  SetupPrefs setup;
  uint16_t reserved2 = 0;
};

// Rotate input: moves the settings of outputs first–last 'times' places on
// (A → B → C → …, the last one to the first); negative moves them back. Mute
// stays with the jack.
void RotateOutputs(OutputConfig out[kNumOutputs], int first, int last, int times);

static_assert(sizeof(Settings) == sizeof(ClockSettings) + 2 + kNumOutputs * sizeof(OutputConfig) + 4 + 4 + 1 + 2 +
                                       kNumIntMods * sizeof(IntModConfig) + 1 +
                                       kMaxGlobalRoutes * sizeof(Route) + sizeof(SetupPrefs) + 2,
              "Settings has padding: add an explicit reserved field");

void DefaultSettings(Settings &s);
void DefaultIntMods(IntModConfig m[kNumIntMods]);
// Keeps every value inside its range (after loading, in case of old data).
void Sanitise(Settings &s);
// Only one TR input can be Clock: setting input n to Clock turns any other Clock
// input into Local (kMod). Returns the input that changed (0–3), or -1.
int ClaimClockRole(Settings &s, int n);

// Storage format: header (magic, firmware, size, checksum) + Settings.
static constexpr uint32_t kSettingsMagic = 0x544B5433;  // 'TKT3'
// The EEPROM of the Teensy 4.0 (1080 bytes). Bytes 0–127 hold the calibration, shared
// with O_C and Phazerville and never moved. The rest is isochron's own, in areas with
// room to grow; the small ones come first, so none stands in the way of another.
static constexpr int kEepromEnd = 1080;
static constexpr int kLayoutAddr = 128;      // 128–135: "this is isochron's layout" and its number
static constexpr int kLoadedSlotAddr = 136;  // 136–143: the preset loaded last, small things
static constexpr int kSetupAddr = 144;       // 144–239: Setup preferences, Function, BPM Monitor
static constexpr int kMasterAddr = 240;      // 240–335: Master Clock
static constexpr int kSpareAddr = 336;       // 336–399: not in use
static constexpr int kSettingsAddr = 400;    // 400–1079: the Current State of Full
// The number of this layout. A start that finds another one, or none (a new Teensy, or
// O_C or Phazerville was installed before), clears bytes 128–1079 and writes it.
static constexpr uint16_t kEepromLayout = 1;
struct StoredHeader { uint32_t magic; uint32_t firmware; uint16_t size; uint16_t checksum; };

// Identifies the firmware version that wrote the settings. A freshly flashed version
// starts from the factory settings (120 BPM, A x1, B x2, C x4, D Bar Trigger); the calibration
// is kept, it lives in its own record.
constexpr uint32_t FirmwareId(const char *v, uint32_t h = 2166136261u) {
  return *v ? FirmwareId(v + 1, (h ^ (uint8_t)*v) * 16777619u) : h;
}
uint16_t SettingsChecksum(const Settings &s);

}  // namespace tt
