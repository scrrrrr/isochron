// isochron – the look of the special start-up modes
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "ui/mode_screen.h"
#include <string.h>

namespace tt {

namespace {
constexpr int kBarH = 11;                         // top and bottom bar
constexpr int kAreaY = kBarH, kAreaH = Gfx::kH - 2 * kBarH;
constexpr int kLineStep = 9, kLineH = 8;
constexpr int kProgGap = 4, kProgH = 7;
constexpr int kScrollBarX = 125;
}  // namespace

void DrawModeScreen(Gfx &g, const char *title, const char *const *lines, int n,
                    const char *foot, float progress) {
  g.Fill(0, 0, Gfx::kW, kBarH);
  g.TextCentre(0, Gfx::kW - 1, 2, title, true);
  g.Fill(0, Gfx::kH - kBarH, Gfx::kW, kBarH);
  g.TextCentre(0, Gfx::kW - 1, Gfx::kH - kBarH + 2, foot, true);

  int h = n > 0 ? (n - 1) * kLineStep + kLineH : 0;
  if (progress >= 0.0f) h += (n > 0 ? kProgGap : 0) + kProgH;
  int y = kAreaY + (kAreaH - h + 1) / 2;
  for (int i = 0; i < n; ++i, y += kLineStep)
    if (lines[i] && *lines[i]) g.TextCentre(0, Gfx::kW - 1, y, lines[i]);
  if (progress >= 0.0f) {
    if (progress > 1.0f) progress = 1.0f;
    const int py = y - kLineStep + kLineH + kProgGap;
    g.Frame(4, py, 120, kProgH);
    g.Fill(6, py + 2, (int)(116 * progress), 3);
  }
  g.RoundDisplayCorners();
}

namespace {
// Wraps the lines into display rows of width 'w': calls row(line, start, len) for each.
template <typename F>
int WrapRows(const char *const *lines, int n, int w, F row) {
  int count = 0;
  for (int i = 0; i < n; ++i) {
    const char *t = lines[i];
    while (*t) {
      constexpr size_t kMax = 63;
      size_t cut = strlen(t);
      char buf[kMax + 1];
      for (;;) {
        const size_t len = cut < kMax ? cut : kMax;
        memcpy(buf, t, len);
        buf[len] = 0;
        if (Gfx::TextWidth(buf) <= w || len == 0) {
          cut = len;
          break;
        }
        size_t gap = len;
        while (gap > 0 && t[gap - 1] != ' ') --gap;
        cut = gap > 1 ? gap - 1 : len - 1;
        while (cut > 1 && ((unsigned char)t[cut] & 0xC0) == 0x80) --cut;
      }
      if (cut == 0) cut = 1;
      row(i, (int)(t - lines[i]), (int)cut, count++);
      t += cut;
      while (*t == ' ') ++t;
    }
  }
  return count;
}
}  // namespace

int DrawModeLog(Gfx &g, const char *title, const char *const *lines, int n, const char *foot, int back) {
  constexpr int kX = 3, kRows = kModeLogRows;
  int w = Gfx::kW - 2 * kX;
  int count = WrapRows(lines, n, w, [](int, int, int, int) {});
  const bool bar = count > kRows;
  if (bar) {
    w = kScrollBarX - 2 - kX;
    count = WrapRows(lines, n, w, [](int, int, int, int) {});
  }
  const int most = count > kRows ? count - kRows : 0;
  if (back > most) back = most;
  if (back < 0) back = 0;
  const int first = most - back;
  g.Fill(0, 0, Gfx::kW, kBarH);
  g.TextCentre(0, Gfx::kW - 1, 2, title, true);
  g.Fill(0, Gfx::kH - kBarH, Gfx::kW, kBarH);
  g.TextCentre(0, Gfx::kW - 1, Gfx::kH - kBarH + 2, foot, true);
  WrapRows(lines, n, w, [&](int i, int start, int len, int k) {
    if (k < first || k >= first + kRows) return;
    char buf[64];
    if (len > 63) len = 63;
    memcpy(buf, lines[i] + start, (size_t)len);
    buf[len] = 0;
    g.Text(kX, kAreaY + 3 + (k - first) * kLineStep, buf);
  });
  if (bar) {
    const int top = kAreaY + 2, h = kAreaH - 4;
    g.VLine(kScrollBarX, top, h, true);
    int th = h * kRows / count;
    if (th < 4) th = 4;
    const int ty = top + (h - th) * first / most;
    g.Fill(kScrollBarX - 1, ty, 3, th);
  }
  g.RoundDisplayCorners();
  return count;
}

}  // namespace tt
