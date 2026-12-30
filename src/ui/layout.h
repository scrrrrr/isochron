// isochron – screen layout grid
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// All positions and spacings of the screens in one place, exactly
// as in the mock-ups: header, list rows on a 9-pixel grid,
// preview, scroll bar and the beat dots of the main screen.
#pragma once

namespace tt {
namespace layout {

// Header.
static constexpr int kHeaderH   = 9;
static constexpr int kHeaderTextY = 1;
static constexpr int kTitleX    = 12;

// List rows.
static constexpr int kRowH      = 9;
// Rows 11, 20, 29, 38, 47, 56: the cursor bar of the last row ends at y 63,
// so even there a light line remains below the inverted text.
static constexpr int kRow0      = 11;
static constexpr int kRowsPlain = 6;
static constexpr int kLabelX    = 3;
static constexpr int kValueRight = 120;

// Preview above the rows.
static constexpr int kPreviewTop  = 12;
static constexpr int kPreviewLine = 25;
static constexpr int kPrevRow0    = 27;
static constexpr int kRowsPreview = 4;

// Scroll bar.
static constexpr int kScrollX = 126;

// Left half of the main screen:
// - the beat row always has the same width; the dots spread evenly across it,
//   whatever the number of beats (from 9 beats it shows text such as "6/12");
// - the transport icon sits above it, left-aligned with the leftmost beat dot;
// - the tempo digits (24 px tall) are centred vertically on the display.
static constexpr int kBeatRowX0       = 7;   // leftmost beat dot
static constexpr int kBeatRowSpan     = 45;  // from the leftmost to the rightmost dot
static constexpr int kBeatRowY        = 52;
static constexpr int kMaxBeatDots     = 8;
static constexpr int kTempoDigitsY    = 20;  // (64 - 24) / 2
static constexpr int kTransportIconX  = kBeatRowX0;
static constexpr int kTransportIconY  = 8;   // icon at y 7–14: 5 px above the digits, as the dots below

// Right half: the four outputs. A circle (clock or transport) or a square (own
// timing, 19 x 19 px, about the same area). The selection frame grows outwards,
// so the empty pixel line between frame and fill stays.
static constexpr int kOutputRadius    = 10;
static constexpr int kSquareHalf      = 9;
static constexpr int kSelectFrameW    = 3;

// x position of beat dot i out of n (n = 1: the leftmost position).
constexpr int BeatDotX(int i, int n) {
  return n <= 1 ? kBeatRowX0 : kBeatRowX0 + (2 * i * kBeatRowSpan + (n - 1)) / (2 * (n - 1));
}

}
}
