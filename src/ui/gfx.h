// isochron – drawing on the display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Simple drawing commands: dots, lines, circles, text in isochron's own
// TICK7 font, large digits for the tempo, and icons.
#pragma once
#include <stdint.h>
#include "ui/font_data.h"

namespace tt {

class Gfx {
public:
  static constexpr int kW = 128, kH = 64;

  // Draws into the image passed in.
  explicit Gfx(uint8_t *frame) : f_(frame) {}
  // Basic shapes.
  void Clear();

  void Pixel(int x, int y, bool on = true);
  bool Get(int x, int y) const;
  void Fill(int x, int y, int w, int h, bool on = true);
  void Invert(int x, int y, int w, int h);
  void Frame(int x, int y, int w, int h);
  void RoundFrame(int x, int y, int w, int h);
  void HLine(int x, int y, int w, bool dotted = false);
  void VLine(int x, int y, int h, bool dotted = false);
  void Line(int x0, int y0, int x1, int y1);
  void Ring(int cx, int cy, int r, bool dotted = false);
  // Ring w pixels wide that grows outwards from radius r, so its inner edge is
  // the same as Ring(cx, cy, r). Used for the selected output on the main screen.
  // dashed = 16 dashes, for a selected output that is muted.
  void ThickRing(int cx, int cy, int r, int w, bool dashed = false);
  // The same band in a checkerboard: a selected output set to Off.
  void ThickRingHalftone(int cx, int cy, int r, int w);
  void Disc(int cx, int cy, int r, bool on = true);

  // Output shapes on the main screen. Square frame with half side h (side
  // 2h+1), w pixels wide, growing outwards like ThickRing. dashed = muted:
  // straight dashes only, no diagonal stripes. Not selected (w = 1): an L in
  // every corner and two 3 px dashes per side. Selected (w > 1): a w x w
  // square in every corner, 3 px blocks, 2 px gaps.
  void SquareFrame(int cx, int cy, int h, int w = 1, bool dashed = false);
  // Mode Off: the mute pattern of the ring with one pixel per dash (8 dots).
  // Selected: each dot drawn w pixels deep outwards. Muted circle, not selected: 8
  // dots on the axes and diagonals. Every second pixel of a ring / a square
  // outline, going round.
  void RingEvery2(int cx, int cy, int r);
  void SquareEvery2(int cx, int cy, int h);
  void MuteDots(int cx, int cy, int r);
  // Muted circle, selected: 8 w x w blocks on the axes and diagonals (ThickRing dashed).
  void MuteBlocks(int cx, int cy, int r, int w);
  // Level fill ("liquid") inside a circle of radius r or a square of half side h:
  // everything below the level line, level 0.0-1.0.
  void LiquidDisc(int cx, int cy, int r, float level);
  void LiquidSquare(int cx, int cy, int h, float level);

  // Rounds the display corners wherever an inverted area (e.g. a header or
  // cursor bar) reaches a corner: clears the corner pixel and the next two
  // pixels along each edge. Call once per frame after drawing everything.
  void RoundDisplayCorners();

  // Text in the TICK7 font. Returns the first free column after it.
  int Text(int x, int y, const char *s, bool inv = false);
  int TextRight(int x_right, int y, const char *s, bool inv = false);
  int TextCentre(int x0, int x1, int y, const char *s, bool inv = false);
  // Text that inverts whatever is underneath, pixel by pixel: readable on an
  // empty, a full and a half-filled background (output letters on the level fill).
  int TextXor(int x, int y, const char *s);
  int TextCentreXor(int x0, int x1, int y, const char *s);
  static int TextWidth(const char *s);
  // TICK10, the larger font of the preset list: y is the top of the line box
  // (kTick10Height rows; capitals start kTick10CapTop rows below it).
  int Text10(int x, int y, const char *s, bool inv = false);
  static int TextWidth10(const char *s);

  // Large digits, 10 × 14 pixels.
  int Big(int x, int y, const char *s);
  static int BigWidth(const char *s);
  // Very large digits for the tempo, 14 × 24 pixels. line = only a thin line
  // (this is how the tempo looks when the clock is stopped or paused).
  int Huge(int x, int y, const char *s, bool line = false);
  int HugeHalf(int x, int y, char c, bool line = false);
  static int HugeWidth(const char *s);
  static int HugeLead(char first);

  // Icon, e.g. Play or Stop.
  int Icon(int x, int y, font::Icon icon, bool inv = false);

private:
  void Glyph(int x, int y, const uint16_t *cols, int w, int h, bool inv);
  uint8_t *f_;
};

}
