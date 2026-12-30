// isochron – start screen
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "ui/start_screen.h"
#include <stdio.h>
#include "ui/frame_pattern.h"
#include "ui/logo_bitmap.h"

namespace tt {

namespace {

// Copies the logo onto the display (lit pixels only).
void DrawLogo(Gfx &g, const uint8_t *bits, int x0, int y0) {
  for (int y = 0; y < logo::kH; ++y) {
    const uint8_t *row = bits + y * logo::kStride;
    for (int x = 0; x < logo::kW; ++x) {
      if (row[x >> 3] & (0x80 >> (x & 7))) g.Pixel(x0 + x, y0 + y);
    }
  }
}

}  // namespace

const char *StartLine(char *buf, int size, const char *version, CalStatus cal) {
  static const char *const kOk[] = {"Calibration OK", "Cal OK"};
  static const char *const kCvDefault[] = {"Calibrated, CV default", "Cal OK, CV default",
                                           "CV default"};
  static const char *const kNone[] = {"NOT CALIBRATED", "NOT CAL."};
  const char *const *list = cal == CalStatus::kOk ? kOk : cal == CalStatus::kCvDefault ? kCvDefault : kNone;
  const int n = cal == CalStatus::kCvDefault ? 3 : 2;
  for (int i = 0; i < n; ++i) {
    snprintf(buf, size, "v%s \xC2\xB7 %s", version, list[i]);
    if (Gfx::TextWidth(buf) <= Gfx::kW - 2) return buf;
  }
  snprintf(buf, size, "v%s", version);
  return buf;
}

void DrawStartScreen(Gfx &g, uint32_t ms, const char *version, CalStatus cal, bool self_test, const char *mode) {
  using namespace start_screen;
  if (self_test && ms >= kDoneMs) {
    for (int y = 0; y < Gfx::kH; ++y)
      for (int x = 0; x < Gfx::kW; ++x)
        g.Pixel(x, y, (kFramePattern[y * 16 + (x >> 3)] & (0x80 >> (x & 7))) != 0);
    return;
  }
  char buf[48];
  g.TextCentre(0, Gfx::kW - 1, kLineY, StartLine(buf, sizeof(buf), version, cal));
  if (!mode) {
    DrawLogo(g, logo::kLogo, (Gfx::kW - logo::kW) / 2, (kAreaH - logo::kH) / 2);
    return;
  }
  DrawLogo(g, logo::kLogo, (Gfx::kW - logo::kW) / 2, (kAreaH - logo::kH) / 2 - 6);
  g.Text10((Gfx::kW - Gfx::TextWidth10(mode)) / 2, 34, mode);
}

}  // namespace tt
