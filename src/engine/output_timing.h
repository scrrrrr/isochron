// isochron – what drives an output, and how it is drawn on the main screen
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Circle = the clock or the transport decides when the output plays
//          (Mode Clock, Euclid, Start, Stop, Gate). A circle is a clock face.
// Square = the output runs on its own timing: Mode Trigger (any shape) or a
//          free-running curve (Shape Curve, Playback Loop, Sync Off).
//          A square is a square wave, i.e. an external trigger.
// Dotted circle = Mode Off.
//
// Transport rules:
// - Outputs started by an input (Mode Trigger) always respond, even while
//   the transport is stopped or paused. Stop ends a running curve at its
//   start value; the next trigger starts it again.
// - Everything else follows the transport: it runs while playing, freezes
//   on pause and goes back to its start on stop.
// - Stop pressed twice sets every output to 0 V, as before.
#pragma once
#include <stdint.h>

namespace tt {

// Output › Rhythm › Mode. kBarTrigger is appended so that stored presets keep
// their meaning.
enum class OutputMode : uint8_t { kClock, kEuclid, kTrigger, kStart, kStop, kGate, kOff, kBarTrigger,
                                  kStep };
// Modes that play a pattern of Steps + Rests (Euclidean computed, Step set by hand).
inline bool PatternMode(OutputMode m) { return m == OutputMode::kEuclid || m == OutputMode::kStep; }

// Output › Wave › Shape. The form runs once per step (Clock, Euclidean), per bar
// (Bar Trigger) or per trigger over Length (External Trigger); Start, Stop and Gate
// always put out pulses. The values are stored in presets and stay as they are:
// 1 and 2 (two former shapes) are free and read as Pulse.
enum class WaveShape : uint8_t {
  kPulse = 0, kSoftPulse = 3, kTriangle, kTrapezoid, kSine, kArch,
  kExpEnv, kLogEnv, kSampleHold, kSmoothRandom
};
static constexpr int kWaveShapeValues = 12;
static constexpr int kNumWaveShapes = 10;    // entries in the Shape list
// The Shape list in menu order.
static constexpr WaveShape kShapeList[kNumWaveShapes] = {
    WaveShape::kPulse,  WaveShape::kSoftPulse, WaveShape::kTriangle, WaveShape::kTrapezoid,
    WaveShape::kSine,   WaveShape::kArch,      WaveShape::kExpEnv,   WaveShape::kLogEnv,
    WaveShape::kSampleHold, WaveShape::kSmoothRandom};
inline int ShapeIndex(WaveShape s) {
  for (int i = 0; i < kNumWaveShapes; ++i) if (kShapeList[i] == s) return i;
  return 0;
}
// A stored value that is a shape of the list (else Pulse).
inline WaveShape ValidShape(int v) {
  for (WaveShape s : kShapeList) if ((int)s == v) return s;
  return WaveShape::kPulse;
}
// Shapes drawn as a voltage (not edges); Pulse is edges.
inline bool GlidingShape(WaveShape s) { return s != WaveShape::kPulse; }
// Shapes whose voltage moves within the step and is refreshed (S&H holds its value).
inline bool RefreshedShape(WaveShape s) { return GlidingShape(s) && s != WaveShape::kSampleHold; }
// Fastest Division index for a shape (kDivisions runs from ×192 down): gliding shapes
// go up to ×96 only; Pulse and S&H keep ×192.
static constexpr int kGlidingMinDivision = 1;
inline int MinDivision(WaveShape s) { return RefreshedShape(s) ? kGlidingMinDivision : 0; }
// Width means something for these shapes (pulse width, place of the peak, hold, decay …).
inline bool ShapeUsesWidth(WaveShape s) {
  return s != WaveShape::kSine && s != WaveShape::kArch && s != WaveShape::kSampleHold &&
         s != WaveShape::kSmoothRandom;
}
// The Mode list in menu order: rhythms on the clock | bar and transport | own
// input | off. Modulating Mode moves along this list.
static constexpr int kNumModeList = 9;
static constexpr OutputMode kModeList[kNumModeList] = {
    OutputMode::kClock, OutputMode::kEuclid, OutputMode::kStep,    OutputMode::kBarTrigger,
    OutputMode::kStart, OutputMode::kStop,   OutputMode::kGate,    OutputMode::kTrigger,
    OutputMode::kOff};
inline int ModeListIndex(OutputMode m) {
  for (int i = 0; i < kNumModeList; ++i) if (kModeList[i] == m) return i;
  return 0;
}
inline bool TakesShape(OutputMode m) {
  return m == OutputMode::kClock || PatternMode(m) || m == OutputMode::kBarTrigger ||
         m == OutputMode::kTrigger;
}
// Output › Wave › Ratchet: a step is played as 2–8 parts. Every shape except Smooth
// Random (it glides from step to step), in the modes that take a shape (Clock,
// Euclidean, Bar Trigger, External Trigger).
static constexpr int kMaxRatchet = 8;
inline bool RatchetShape(WaveShape s) { return s != WaveShape::kSmoothRandom; }
inline bool TakesRatchet(OutputMode m, WaveShape s) { return TakesShape(m) && RatchetShape(s); }

enum class OutputGlyph : uint8_t {
  kCircle,        // driven by clock or transport
  kSquare,        // own timing
  kLetterOnly,    // Mode Off: just the letter; selected: the thick solid ring
};

// free_loop: Shape Curve with Playback Loop and Sync Off (planned).
OutputGlyph GlyphFor(OutputMode mode, bool free_loop);

// Does this output follow Start / Pause / Stop? (Mode Trigger does not.)
bool FollowsTransport(OutputMode mode, bool free_loop);

// What an output does when the transport stops.
enum class StopAction : uint8_t {
  kNone,           // Mode Off
  kBackToStart,    // follows the transport: back to its first step / point
  kEndRunningCurve // Mode Trigger: a running curve ends at its start value
};
StopAction OnStop(OutputMode mode, bool free_loop);

}  // namespace tt
