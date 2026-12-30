// isochron – drawing on the display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "ui/gfx.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

namespace tt {

using namespace font;

namespace {

uint16_t NextCodepoint(const char *&s) {
  const uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 0x1F) << 6) | ((uint8_t)*s++ & 0x3F);
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
    uint16_t cp = ((c & 0x0F) << 12) | (((uint8_t)s[0] & 0x3F) << 6) | ((uint8_t)s[1] & 0x3F);
    s += 2;
    return cp;
  }
  return '?';
}

int GlyphIndex(uint16_t cp) {
  for (int i = 0; i < kTick7Count; ++i)
    if (tick7_map[i].codepoint == cp) return tick7_map[i].glyph;
  return kTick7Fallback;
}

int GlyphIndex10(uint16_t cp) {
  for (int i = 0; i < kTick10Count; ++i)
    if (tick10_map[i].codepoint == cp) return tick10_map[i].glyph;
  return kTick10Fallback;
}

int CharIndex(const char *set, char c) {
  const char *p = strchr(set, c);
  return p && c ? (int)(p - set) : -1;
}

}

void Gfx::Clear() { memset(f_, 0, kW * kH / 8); }

void Gfx::Pixel(int x, int y, bool on) {
  if ((unsigned)x >= kW || (unsigned)y >= kH) return;
  uint8_t &b = f_[(y >> 3) * kW + x];
  const uint8_t m = 1u << (y & 7);
  if (on) b |= m; else b &= ~m;
}

bool Gfx::Get(int x, int y) const {
  if ((unsigned)x >= kW || (unsigned)y >= kH) return false;
  return f_[(y >> 3) * kW + x] & (1u << (y & 7));
}

void Gfx::Fill(int x, int y, int w, int h, bool on) {
  for (int yy = y; yy < y + h; ++yy)
    for (int xx = x; xx < x + w; ++xx) Pixel(xx, yy, on);
}

void Gfx::Invert(int x, int y, int w, int h) {
  for (int yy = y; yy < y + h; ++yy)
    for (int xx = x; xx < x + w; ++xx) Pixel(xx, yy, !Get(xx, yy));
}

void Gfx::Frame(int x, int y, int w, int h) {
  HLine(x, y, w);
  HLine(x, y + h - 1, w);
  VLine(x, y, h);
  VLine(x + w - 1, y, h);
}

void Gfx::RoundFrame(int x, int y, int w, int h) {
  Frame(x, y, w, h);
  Pixel(x, y, false);
  Pixel(x + w - 1, y, false);
  Pixel(x, y + h - 1, false);
  Pixel(x + w - 1, y + h - 1, false);
}

void Gfx::HLine(int x, int y, int w, bool dotted) {
  for (int xx = x; xx < x + w; ++xx)
    if (!dotted || !(xx & 1)) Pixel(xx, y);
}

void Gfx::VLine(int x, int y, int h, bool dotted) {
  for (int yy = y; yy < y + h; ++yy)
    if (!dotted || !(yy & 1)) Pixel(x, yy);
}

void Gfx::Line(int x0, int y0, int x1, int y1) {
  const int dx = abs(x1 - x0), dy = -abs(y1 - y0);
  const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    Pixel(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void Gfx::Ring(int cx, int cy, int r, bool dotted) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    const int pts[8][2] = {{x, y}, {y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
    for (int i = 0; i < 8; ++i) {
      if (dotted && ((y / 2 + i) & 1)) continue;
      Pixel(cx + pts[i][0], cy + pts[i][1]);
    }
    ++y;
    if (err < 0) err += 2 * y + 1;
    else { --x; err += 2 * (y - x) + 1; }
  }
}

// Muted square: is position t (distance from the middle of a side) drawn?
static bool SquareDashOn(int t, bool selected) {
  if (t < 0) t = -t;
  if (selected) return t >= 9 || (t >= 4 && t <= 6) || t <= 1;
  return t >= 7 || (t >= 2 && t <= 4);
}

void Gfx::SquareFrame(int cx, int cy, int h, int w, bool dashed) {
  for (int k = 0; k < w; ++k) {
    const int a = h + k;  // grows outwards, so the empty line inside stays
    for (int t = -a; t <= a; ++t) {
      if (dashed && !SquareDashOn(t, w > 1)) continue;
      Pixel(cx + t, cy - a);
      Pixel(cx + t, cy + a);
      Pixel(cx - a, cy + t);
      Pixel(cx + a, cy + t);
    }
  }
}

namespace {
// Angular distance in degrees from (x, y) to the nearest of the 8 directions
// (axes and diagonals).
float OffMuteAxis(int x, int y) {
  float a = atan2f((float)y, (float)x) * 57.2957795f;
  if (a < 0) a += 360.0f;
  const float m = fmodf(a, 45.0f);
  return m < 22.5f ? m : 45.0f - m;
}
constexpr float kMuteDotDeg = 9.5f;
constexpr float kMuteBlockDeg = 13.0f;
}  // namespace

void Gfx::RingEvery2(int cx, int cy, int r) {
  int px[96][2], n = 0;
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    const int pts[8][2] = {{x, y}, {y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
    for (const auto &p : pts) {
      bool dup = false;
      for (int k = 0; k < n && !dup; ++k) dup = px[k][0] == p[0] && px[k][1] == p[1];
      if (!dup && n < 96) { px[n][0] = p[0]; px[n][1] = p[1]; ++n; }
    }
    ++y;
    if (err < 0) err += 2 * y + 1;
    else { --x; err += 2 * (y - x) + 1; }
  }
  float a[96];
  for (int k = 0; k < n; ++k) a[k] = atan2f((float)px[k][1], (float)px[k][0]);
  for (int i = 1; i < n; ++i)
    for (int j = i; j > 0 && a[j] < a[j - 1]; --j) {
      const float t = a[j]; a[j] = a[j - 1]; a[j - 1] = t;
      const int t0 = px[j][0], t1 = px[j][1];
      px[j][0] = px[j - 1][0]; px[j][1] = px[j - 1][1];
      px[j - 1][0] = t0; px[j - 1][1] = t1;
    }
  for (int k = 0; k < n; k += 2) Pixel(cx + px[k][0], cy + px[k][1]);
}

void Gfx::SquareEvery2(int cx, int cy, int h) {
  int k = 0;
  for (int t = -h; t < h; ++t, ++k) if (!(k & 1)) Pixel(cx + t, cy - h);
  for (int t = -h; t < h; ++t, ++k) if (!(k & 1)) Pixel(cx + h, cy + t);
  for (int t = h; t > -h; --t, ++k) if (!(k & 1)) Pixel(cx + t, cy + h);
  for (int t = h; t > -h; --t, ++k) if (!(k & 1)) Pixel(cx - h, cy + t);
}

void Gfx::MuteDots(int cx, int cy, int r) {
  // 8 short arcs of the ring, on the axes and the diagonals: the pixel on each
  // direction and its neighbour on either side along the circle. Same pixels
  // as Ring(), so it stays round.
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    const int pts[8][2] = {{x, y}, {y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
    for (const auto &p : pts)
      if (OffMuteAxis(p[0], p[1]) <= kMuteDotDeg) Pixel(cx + p[0], cy + p[1]);
    ++y;
    if (err < 0) err += 2 * y + 1;
    else { --x; err += 2 * (y - x) + 1; }
  }
}

void Gfx::MuteBlocks(int cx, int cy, int r, int w) {
  // Selected muted circle: 8 pieces of the thick band, on the axes and the
  // diagonals, wider along the circle to match the arcs of MuteDots.
  const int inner = (2 * r - 1) * (2 * r - 1);
  const int outer = (2 * (r + w) - 1) * (2 * (r + w) - 1);
  const int reach = r + w + 1;
  for (int y = -reach; y <= reach; ++y)
    for (int x = -reach; x <= reach; ++x) {
      const int d4 = 4 * (x * x + y * y);
      if (d4 < inner || d4 >= outer) continue;
      if (OffMuteAxis(x, y) <= kMuteBlockDeg) Pixel(cx + x, cy + y);
    }
}

void Gfx::LiquidDisc(int cx, int cy, int r, float level) {
  if (level <= 0.0f) return;
  if (level > 1.0f) level = 1.0f;
  const int top = cy + r + 1 - static_cast<int>(lroundf(level * (2 * r + 1)));
  for (int y = -r; y <= r; ++y) {
    if (cy + y < top) continue;
    for (int x = -r; x <= r; ++x) {
      if (4 * (x * x + y * y) <= (2 * r + 1) * (2 * r + 1) - 2) Pixel(cx + x, cy + y);
    }
  }
}

void Gfx::LiquidSquare(int cx, int cy, int h, float level) {
  if (level <= 0.0f) return;
  if (level > 1.0f) level = 1.0f;
  const int top = cy + h + 1 - static_cast<int>(lroundf(level * (2 * h + 1)));
  for (int y = -h; y <= h; ++y) {
    if (cy + y >= top) for (int x = -h; x <= h; ++x) Pixel(cx + x, cy + y);
  }
}

void Gfx::ThickRing(int cx, int cy, int r, int w, bool dashed) {
  // Solid: the normal rings r, r+1, ... plus every pixel whose centre lies inside
  // the band, so that there are no gaps between the rings.
  if (dashed) {
    MuteBlocks(cx, cy, r, w);
    return;
  }
  for (int k = 0; k < w; ++k) Ring(cx, cy, r + k);
  const int inner = (2 * r - 1) * (2 * r - 1);
  const int outer = (2 * (r + w) - 1) * (2 * (r + w) - 1);
  const int reach = r + w + 1;
  for (int y = -reach; y <= reach; ++y) {
    for (int x = -reach; x <= reach; ++x) {
      const int d4 = 4 * (x * x + y * y);
      if (d4 < inner || d4 >= outer) continue;
      Pixel(cx + x, cy + y);
    }
  }
}

void Gfx::ThickRingHalftone(int cx, int cy, int r, int w) {
  // The band of ThickRing with every other pixel, in a checkerboard: a selected output
  // set to Off, so that it does not look like a selected output in use.
  ThickRing(cx, cy, r, w);
  const int reach = r + w + 1;
  const int keep = (2 * r - 3) * (2 * r - 3);
  for (int y = -reach; y <= reach; ++y)
    for (int x = -reach; x <= reach; ++x)
      if (((x + y) & 1) && 4 * (x * x + y * y) >= keep) Pixel(cx + x, cy + y, false);
}

void Gfx::RoundDisplayCorners() {
  // Corner position and the direction towards the inside of the display.
  const int corners[4][4] = {{0, 0, 1, 1}, {kW - 1, 0, -1, 1}, {0, kH - 1, 1, -1}, {kW - 1, kH - 1, -1, -1}};
  for (const auto &c : corners) {
    const int x = c[0], y = c[1], dx = c[2], dy = c[3];
    // Only where the corner sits inside a filled (inverted) area.
    if (!(Get(x, y) && Get(x + dx, y) && Get(x, y + dy))) continue;
    for (int k = 0; k < 3; ++k) {
      Pixel(x + k * dx, y, false);
      Pixel(x, y + k * dy, false);
    }
  }
}

void Gfx::Disc(int cx, int cy, int r, bool on) {
  const int rr = r * r + (r * 6) / 10;
  for (int y = -r; y <= r; ++y)
    for (int x = -r; x <= r; ++x)
      if (x * x + y * y <= rr) Pixel(cx + x, cy + y, on);
}

void Gfx::Glyph(int x, int y, const uint16_t *cols, int w, int h, bool inv) {
  for (int c = 0; c < w; ++c) {
    const uint16_t v = cols[c];
    for (int r = 0; r < h; ++r)
      if (v & (1u << r)) Pixel(x + c, y + r, !inv);
  }
}

int Gfx::Text10(int x, int y, const char *s, bool inv) {
  while (*s) {
    const GlyphInfo &g = tick10_index[GlyphIndex10(NextCodepoint(s))];
    Glyph(x, y, tick10_data + g.offset, g.width, g.height, inv);
    x += g.width + 1;
  }
  return x - 1;
}

int Gfx::TextWidth10(const char *s) {
  int w = 0;
  while (*s) w += tick10_index[GlyphIndex10(NextCodepoint(s))].width + 1;
  return w > 0 ? w - 1 : 0;
}

// U+200A (hair space): one extra blank column between two glyphs, no glyph of its own
// .
static constexpr uint32_t kHairSpace = 0x200A;

int Gfx::Text(int x, int y, const char *s, bool inv) {
  while (*s) {
    const uint32_t cp = NextCodepoint(s);
    if (cp == kHairSpace) { ++x; continue; }
    const GlyphInfo &g = tick7_index[GlyphIndex(cp)];
    Glyph(x, y, tick7_data + g.offset, g.width, g.height, inv);
    x += g.width + 1;
  }
  return x - 1;
}

int Gfx::TextWidth(const char *s) {
  int w = 0;
  while (*s) {
    const uint32_t cp = NextCodepoint(s);
    w += cp == kHairSpace ? 1 : tick7_index[GlyphIndex(cp)].width + 1;
  }
  return w ? w - 1 : 0;
}

int Gfx::TextRight(int x_right, int y, const char *s, bool inv) {
  return Text(x_right - TextWidth(s) + 1, y, s, inv);
}

int Gfx::TextXor(int x, int y, const char *s) {
  while (*s) {
    const GlyphInfo &g = tick7_index[GlyphIndex(NextCodepoint(s))];
    const uint16_t *cols = tick7_data + g.offset;
    for (int c = 0; c < g.width; ++c) {
      for (int r = 0; r < g.height; ++r) {
        if (cols[c] & (1u << r)) Pixel(x + c, y + r, !Get(x + c, y + r));
      }
    }
    x += g.width + 1;
  }
  return x - 1;
}

int Gfx::TextCentreXor(int x0, int x1, int y, const char *s) {
  return TextXor(x0 + (x1 - x0 + 1 - TextWidth(s)) / 2, y, s);
}

int Gfx::TextCentre(int x0, int x1, int y, const char *s, bool inv) {
  return Text(x0 + (x1 - x0 + 1 - TextWidth(s)) / 2, y, s, inv);
}

int Gfx::Big(int x, int y, const char *s) {
  for (; *s; ++s) {
    const int i = CharIndex(kBigChars, *s);
    if (i < 0) { x += 6; continue; }
    const GlyphInfo &g = big_index[i];
    Glyph(x, y, big_data + g.offset, g.width, g.height, false);
    x += g.width + 2;
  }
  return x - 2;
}

int Gfx::BigWidth(const char *s) {
  int w = 0;
  for (; *s; ++s) {
    const int i = CharIndex(kBigChars, *s);
    w += (i < 0 ? 6 : big_index[i].width + 2);
  }
  return w ? w - 2 : 0;
}

int Gfx::Huge(int x, int y, const char *s, bool line) {
  for (; *s; ++s) {
    const int i = CharIndex(kHugeChars, *s);
    if (i < 0) { x += 5; continue; }
    const GlyphInfo &g = huge_index[i];
    const uint32_t *cols = huge_data + g.offset;
    for (int c = 0; c < g.width; ++c) {
      for (int r = 0; r < g.height; ++r) {
        if (!(cols[c] & (1u << r))) continue;
        if (line) {
          if (c == 0 || c == g.width - 1 || r == 0 || r == g.height - 1) continue;
          const uint32_t m = 7u << (r - 1);
          if ((cols[c - 1] & m) != m || (cols[c] & m) != m || (cols[c + 1] & m) != m) continue;
        }
        Pixel(x + c, y + r);
      }
    }
    x += g.width + 3;
  }
  return x - 3;
}

int Gfx::HugeHalf(int x, int y, char ch, bool line) {
  const int i = CharIndex(kHugeChars, ch);
  if (i < 0) return 0;
  const GlyphInfo &g = huge_index[i];
  const uint32_t *cols = huge_data + g.offset;
  auto on = [&](int c, int r) { return c >= 0 && c < g.width && r >= 0 && r < g.height && (cols[c] >> r & 1u); };
  for (int c = 0; c < g.width; ++c)
    for (int r = 0; r < g.height; ++r) {
      if (line) {
        bool mid = true;
        for (int dc = -1; dc <= 1; ++dc)
          for (int dr = -1; dr <= 1; ++dr) mid = mid && on(c + dc, r + dr);
        if (mid) Pixel(x + c / 2, y + r / 2);
      } else if (!(c & 1) && !(r & 1)) {
        if (on(c, r) + on(c + 1, r) + on(c, r + 1) + on(c + 1, r + 1) >= 2) Pixel(x + c / 2, y + r / 2);
      }
    }
  return g.width / 2;
}

int Gfx::HugeWidth(const char *s) {
  int w = 0;
  for (; *s; ++s) {
    const int i = CharIndex(kHugeChars, *s);
    w += (i < 0 ? 5 : huge_index[i].width + 3);
  }
  return w ? w - 3 : 0;
}

int Gfx::HugeLead(char first) {
  const int i = CharIndex(kHugeChars, first);
  if (i < 0) return 0;
  const GlyphInfo &g = huge_index[i];
  for (int c = 0; c < g.width; ++c)
    if (huge_data[g.offset + c]) return c;
  return 0;
}

int Gfx::Icon(int x, int y, font::Icon icon, bool inv) {
  const GlyphInfo &g = icon_index[static_cast<int>(icon)];
  Glyph(x, y, icon_data + g.offset, g.width, g.height, inv);
  return x + g.width;
}

}
