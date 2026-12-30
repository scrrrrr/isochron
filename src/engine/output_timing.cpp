// isochron – what drives an output, and how it is drawn on the main screen
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/output_timing.h"

namespace tt {

OutputGlyph GlyphFor(OutputMode mode, bool free_loop) {
  if (mode == OutputMode::kOff) return OutputGlyph::kLetterOnly;
  if (mode == OutputMode::kTrigger) return OutputGlyph::kSquare;
  // A free-running curve has its own time, even though Start/Stop control it.
  if (free_loop) return OutputGlyph::kSquare;
  return OutputGlyph::kCircle;
}

bool FollowsTransport(OutputMode mode, bool /*free_loop*/) {
  // Only outputs started by an input ignore the transport.
  return mode != OutputMode::kTrigger && mode != OutputMode::kOff;
}

StopAction OnStop(OutputMode mode, bool free_loop) {
  if (mode == OutputMode::kOff) return StopAction::kNone;
  if (mode == OutputMode::kTrigger) return StopAction::kEndRunningCurve;
  (void)free_loop;
  return StopAction::kBackToStart;
}

}  // namespace tt
