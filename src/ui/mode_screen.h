// isochron – the look of the special start-up modes Copyright (C) 2026 isochron
// contributors – GPLv3, see LICENSE
//
// Restore Defaults, calibration and USB serial mode share one look that the normal
// screens never use: a bar at the top with the title, a bar at the bottom with what
// to do, and rounded corners. The lines between them are centred both ways.
#pragma once
#include "ui/gfx.h"

namespace tt {

// 'lines' may hold empty strings for a gap. 'progress' 0–1 draws a bar below the
// lines; below 0 draws none.
void DrawModeScreen(Gfx &g, const char *title, const char *const *lines, int n,
                    const char *foot, float progress = -1.0f);

// The same frame with a log in the middle, left-aligned like a terminal: long lines wrap at word gaps, the newest lines are shown, the newest last. back:
// display rows scrolled up from the newest; more rows than fit show a scroll bar on the
// right and the text gets narrower. Returns the number of display rows, for the caller to
// keep 'back' within them.
int DrawModeLog(Gfx &g, const char *title, const char *const *lines, int n, const char *foot, int back = 0);
static constexpr int kModeLogRows = 4;  // rows the log shows at once

}  // namespace tt
