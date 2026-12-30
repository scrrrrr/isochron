// isochron – reading the calibration
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Format and defaults from O_C / Phazerville OC_calibration.cpp,
// (C) Patrick Dowling, Tim Churches, Max Stadler. Modified for isochron.
#include "hal/calibration.h"
#include <Arduino.h>
#include <EEPROM.h>
#include <string.h>

namespace tt {

CalData Calibration::data_;
bool Calibration::loaded_ = false;
bool Calibration::have_backup_ = false;
uint16_t Calibration::stored_scale_ = 0;
uint16_t Calibration::cv_scale_[4] = {0, 0, 0, 0};
bool Calibration::per_input_ = false;

namespace {

constexpr uint32_t FourCC(char a, char b, char c, uint8_t d) {
  return ((uint32_t)(uint8_t)a << 24) | ((uint32_t)(uint8_t)b << 16) |
         ((uint32_t)(uint8_t)c << 8) | (uint32_t)d;
}
constexpr uint32_t kCalFourCC = FourCC('C', 'A', 'L', 1);

struct PageHeader {
  uint32_t fourcc;
  uint32_t generation;
  uint16_t size;
  uint16_t checksum;
} __attribute__((aligned(2)));

struct Page {
  PageHeader header;
  CalData data;
} __attribute__((aligned(2)));
static_assert(sizeof(Page) == 128, "calibration page must be 128 bytes (one O_C page)");

uint16_t Checksum(const Page &p) {
  uint16_t c = 0;
  const uint8_t *b = reinterpret_cast<const uint8_t *>(&p.data);
  for (size_t i = 0; i < sizeof(Page) - sizeof(PageHeader); ++i) c += b[i];
  return c ^ 0xffff;
}

constexpr uint16_t kDefaultDacOffset = 4890;
constexpr uint16_t kDefaultAdcOffset = (uint16_t)(4096 * 0.6666667f);
constexpr uint16_t kDefaultPitchScale = 120 << 7;

}

void Calibration::SetDefaults() {
  memset(&data_, 0, sizeof(data_));
  for (int ch = 0; ch < 4; ++ch) {
    for (int i = 0; i <= kCalOctaves; ++i) {
      uint32_t v = (uint32_t)i * 65535u / kCalOctaves;
      if (i < kCalOctaves) v += kDefaultDacOffset;
      data_.dac_octaves[ch][i] = v > 65535 ? 65535 : (uint16_t)v;
    }
    data_.adc_offset[ch] = kDefaultAdcOffset;
  }
  data_.adc_pitch_scale = kDefaultPitchScale;
  data_.display_offset = 2;
  data_.screensaver_timeout = 25;
}

// Same fix-ups as Phazerville (OC_calibration.cpp): a record in which the CV
// inputs were never calibrated stores a CV scale of 0, which would make every
// CV input read 0 V. Such values are replaced by the defaults.
void Calibration::FixUp() {
  if (data_.adc_pitch_scale == 0) data_.adc_pitch_scale = kDefaultPitchScale;
  if (data_.screensaver_timeout == 0) data_.screensaver_timeout = 25;
}

bool Calibration::Load() {
  SetDefaults();
  Page page;
  uint8_t *dst = reinterpret_cast<uint8_t *>(&page);
  // Read and check the first 128 bytes of the EEPROM: identifier, size and
  // checksum must match, otherwise the approximate values remain.
  for (size_t i = 0; i < sizeof(Page); ++i) dst[i] = EEPROM.read(i);

  loaded_ = page.header.fourcc == kCalFourCC &&
            page.header.size == sizeof(CalData) &&
            page.header.checksum == Checksum(page);
  if (loaded_) memcpy(&data_, &page.data, sizeof(CalData));
  stored_scale_ = loaded_ ? data_.adc_pitch_scale : 0;
  FixUp();
  DecodeScales();
  return loaded_;
}

namespace {
constexpr uint8_t kScaleMarker = 'T';
constexpr uint8_t kScaleVersion = 1;
constexpr uint16_t kScaleMin = 12000, kScaleMax = 19000;

uint8_t ScaleCheck(const uint16_t s[4]) {
  uint8_t c = 0xA5;
  for (int i = 0; i < 4; ++i) c = (uint8_t)((c << 1 | c >> 7) ^ (s[i] & 0xFF) ^ (s[i] >> 8));
  return c;
}
}  // namespace

void PackCvScales(CalData &d, const uint16_t scales[4]) {
  d.adc_pitch_scale = scales[0];
  d.adc_pitch_offset = (int16_t)scales[1];
  d.reserved1 = (uint32_t)scales[2] | ((uint32_t)scales[3] << 16);
  d.reserved0[0] = kScaleMarker;
  d.reserved0[1] = kScaleVersion;
  d.reserved0[2] = ScaleCheck(scales);
}

bool UnpackCvScales(const CalData &d, uint16_t scales[4]) {
  if (d.reserved0[0] != kScaleMarker || d.reserved0[1] != kScaleVersion) return false;
  const uint16_t s[4] = {d.adc_pitch_scale, (uint16_t)d.adc_pitch_offset,
                         (uint16_t)(d.reserved1 & 0xFFFF), (uint16_t)(d.reserved1 >> 16)};
  if (d.reserved0[2] != ScaleCheck(s)) return false;
  for (int i = 0; i < 4; ++i)
    if (s[i] < kScaleMin || s[i] > kScaleMax) return false;
  for (int i = 0; i < 4; ++i) scales[i] = s[i];
  return true;
}

void Calibration::DecodeScales() {
  per_input_ = loaded_ && UnpackCvScales(data_, cv_scale_);
  if (!per_input_)
    for (int i = 0; i < 4; ++i) cv_scale_[i] = data_.adc_pitch_scale;
}

namespace {
uint8_t g_backup[128];  // the record before the last SaveCv()

void ReadPage(Page &page) {
  uint8_t *dst = reinterpret_cast<uint8_t *>(&page);
  for (size_t i = 0; i < sizeof(Page); ++i) dst[i] = EEPROM.read(i);
}

// Writes only the bytes that differ, then reads everything back.
bool WritePageVerified(const Page &page) {
  const uint8_t *src = reinterpret_cast<const uint8_t *>(&page);
  for (size_t i = 0; i < sizeof(Page); ++i) {
    if (EEPROM.read(i) != src[i]) EEPROM.write(i, src[i]);
  }
  for (size_t i = 0; i < sizeof(Page); ++i) {
    if (EEPROM.read(i) != src[i]) return false;
  }
  return true;
}
}  // namespace

bool Calibration::SaveCv(const uint16_t offsets[4], const uint16_t scales[4]) {
  Page page;
  ReadPage(page);
  // Never create a record from scratch: that would replace the DAC table with defaults.
  if (page.header.fourcc != kCalFourCC || page.header.size != sizeof(CalData) ||
      page.header.checksum != Checksum(page)) {
    return false;
  }
  memcpy(g_backup, &page, sizeof(Page));
  have_backup_ = true;
  for (int ch = 0; ch < 4; ++ch) page.data.adc_offset[ch] = offsets[ch];
  PackCvScales(page.data, scales);
  page.header.generation = page.header.generation + 1;
  page.header.checksum = Checksum(page);
  if (!WritePageVerified(page)) return false;
  return Load();
}

void Calibration::SetCvScales(const uint16_t scales[4]) {
  PackCvScales(data_, scales);
  for (int i = 0; i < 4; ++i) cv_scale_[i] = scales[i];
  per_input_ = true;
}

bool Calibration::SaveAll() {
  Page page;
  ReadPage(page);
  const bool had = page.header.fourcc == kCalFourCC && page.header.size == sizeof(CalData) &&
                   page.header.checksum == Checksum(page);
  page.header.fourcc = kCalFourCC;
  page.header.generation = had ? page.header.generation + 1 : 1;
  page.header.size = sizeof(CalData);
  memcpy(&page.data, &data_, sizeof(CalData));
  page.header.checksum = Checksum(page);
  if (!WritePageVerified(page)) return false;
  return Load();
}

bool Calibration::UndoCv() {
  if (!have_backup_) return false;
  Page page;
  memcpy(&page, g_backup, sizeof(Page));
  if (!WritePageVerified(page)) return false;
  have_backup_ = false;
  Load();
  return true;
}

uint16_t Calibration::MillivoltsToDac(int ch, int32_t mv) {
  // The calibration knows the DAC value for every whole volt from −3 to +7 V.
  // In between it is interpolated in a straight line; outside it is limited.
  int32_t pos = mv + kCalOctaveZero * 1000;
  if (pos < 0) pos = 0;
  if (pos > kCalOctaves * 1000) pos = kCalOctaves * 1000;
  const int32_t idx = pos / 1000;
  const int32_t frac = pos - idx * 1000;
  int32_t s = data_.dac_octaves[ch][idx];
  if (frac) s += (frac * ((int32_t)data_.dac_octaves[ch][idx + 1] - s)) / 1000;
  if (s < 0) s = 0;
  if (s > 65535) s = 65535;
  return (uint16_t)s;
}

uint16_t Calibration::VoltsToDac(int ch, float volts) {
  return MillivoltsToDac(ch, (int32_t)lroundf(volts * 1000.0f));
}

float Calibration::AdcToVolts(int ch, int32_t value) {
  return (float)value * (float)cv_scale_[ch & 3] / (4096.0f * 12.0f * 128.0f);
}

}
