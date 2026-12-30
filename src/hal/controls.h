// isochron – buttons and encoders
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Debounce and quadrature decoding after O_C UI/ui_button.h and UI/ui_encoder.h
// (C) 2016 Patrick Dowling. Modified for isochron: long press fires when the hold
// time is reached (not on release), configurable hold time, event queue.
//
// Reads the two buttons and the two encoders a thousand times per second
// and reports each action as an event: turned, pressed, long-pressed,
// released. Fast turning counts several times (acceleration).
#pragma once
#include <stdint.h>

namespace tt {

// The four controls.
enum class Ctl : uint8_t { kButtonL = 0, kButtonR, kEncL, kEncR, kCount };
// What happened: turned, pressed (click), long-pressed, released after a long
// press, or a button just went down (kDown, for tap tempo: the moment of the touch).
enum class EvType : uint8_t { kNone = 0, kTurn, kPress, kLongPress, kRelease, kDown };

// An event with its control, turning direction and buttons held.
struct Event {
  EvType type;
  Ctl ctl;
  int8_t delta;
  uint8_t held;
};

class Controls {
public:
  // Set up; the turning direction comes from the calibration.
  static void Init(bool enc_l_reversed, bool enc_r_reversed, uint16_t hold_ms = 500);
  static void Poll();
  // Fetches the next event. false = none there.
  static bool Next(Event &ev);
  // Is this control being held down right now?
  static bool held(Ctl c);
  static void set_hold_ms(uint16_t ms) { hold_ms_ = ms; }
  static uint32_t dropped() { return dropped_; }

private:
  static void Push(EvType t, Ctl c, int8_t d);
  static uint16_t hold_ms_;
  static volatile uint32_t dropped_;
};

}
