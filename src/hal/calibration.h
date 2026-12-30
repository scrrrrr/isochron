// isochron – reading the calibration
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Storage format from O_C OC_calibration.h / util_pagestorage.h
// (C) 2015-2017 Patrick Dowling, Tim Churches, Max Stadler; unchanged in Phazerville.
// Modified for isochron: loader, float conversions, own calibration screens.
//
// Reads the calibration stored in the module (e.g. from the
// Phazerville firmware). Only isochron's own calibration changes it. It is used to
// convert volts into DAC values and input readings into volts.
//
// Per-input CV scales: O_C keeps one CV scale for all four inputs. isochron
// measures each input and keeps the scales of CV2-CV4 in three fields of the
// same record that O_C and Phazerville never use (adc_pitch_offset, reserved0,
// reserved1), with a marker and a check byte. Phazerville keeps these fields as
// they are and still reads CV1's scale from adc_pitch_scale. If the check fails
// (e.g. CV1 was re-calibrated elsewhere), all inputs use that one scale again.
// The scales use no other EEPROM area. (isochron's settings live in bytes 128–1079,
// which Phazerville uses too: the calibration survives a change of firmware, the stored
// settings of the other firmware do not.)
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace tt {

static constexpr int kCalOctaves  = 10;
static constexpr int kCalOctaveZero = 3;

// Contents of the calibration, exactly as O_C and Phazerville store it.
struct CalData {
  uint16_t dac_octaves[4][kCalOctaves + 1];
  uint16_t adc_offset[4];
  uint16_t adc_pitch_scale;
  int16_t  adc_pitch_offset;
  uint8_t  display_offset;
  uint32_t flags;
  uint8_t  screensaver_timeout;
  uint8_t  reserved0[3];
  uint32_t reserved1;

  bool enc_r_reversed() const { return flags & 0x1; }
  bool enc_l_reversed() const { return flags & 0x2; }
  bool flip_screen()    const { return flags & 0x4; }
  bool flip_controls()  const { return flags & 0x8; }
};
static_assert(sizeof(CalData) == 116, "CalData must match the O_C record exactly");

class Calibration {
public:
  // Reads the calibration. false = none found; approximate values then
  // apply and the output voltages are less accurate.
  static bool Load();
  static bool loaded() { return loaded_; }
  // Replaces values a record may leave at 0 (CV scale, screensaver time).
  static void FixUp();

  // Writes new CV offsets and the four CV scales into the stored record and leaves
  // every other byte (above all the DAC table) as it is. Only works on a valid record.
  // The old 128 bytes are kept in RAM, so UndoCv() can restore them until power-off.
  // Returns false if there is no valid record or the read-back check fails.
  static bool SaveCv(const uint16_t offsets[4], const uint16_t scales[4]);
  static bool UndoCv();
  static bool can_undo() { return have_backup_; }
  // CV scale as stored in the record (0 = never calibrated; then the default is used).
  static uint16_t stored_cv_scale() { return stored_scale_; }
  // Scale used for input ch (its own if stored, otherwise the common one).
  static uint16_t cv_scale(int ch) { return cv_scale_[ch]; }
  static bool per_input_scales() { return per_input_; }
  static const CalData &data() { return data_; }

  // Desired output voltage in volts → value for the DAC.
  static uint16_t VoltsToDac(int ch, float volts);
  // The same in millivolts, faster, for the heartbeat.
  static uint16_t MillivoltsToDac(int ch, int32_t mv);
  // Reading of CV input ch → volts.
  static float AdcToVolts(int ch, int32_t value);

  // ---- isochron's own calibration The values in use, changed directly by the
  // calibration screens (the outputs and the CV readings follow at once).
  static CalData &edit() { return data_; }
  // Sets the scales of CV1–CV4 in the values in use (CV1 where O_C keeps it).
  static void SetCvScales(const uint16_t scales[4]);
  // Writes the values in use as the stored record, also where there was none yet
  // (generation + 1), and reads it back. false = the read-back check failed.
  static bool SaveAll();

  // Approximate values in case no calibration is stored.
  static void SetDefaults();

private:
  static CalData data_;
  static bool loaded_;
  static bool have_backup_;
  static uint16_t stored_scale_;
  static uint16_t cv_scale_[4];
  static bool per_input_;
  static void DecodeScales();
};

// Packs and checks the per-input scales in the unused record fields (host-tested).
void PackCvScales(CalData &d, const uint16_t scales[4]);
bool UnpackCvScales(const CalData &d, uint16_t scales[4]);

}
