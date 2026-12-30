// isochron – buttons and encoders
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// After O_C UI/ui_button.h, UI/ui_encoder.h (C) 2016 Patrick Dowling. Modified.
#include "hal/controls.h"
#include <Arduino.h>
#include "hal/pins.h"

namespace tt {

uint16_t Controls::hold_ms_ = 500;
volatile uint32_t Controls::dropped_ = 0;

namespace {

struct Button {
  uint8_t pin;
  uint8_t state = 0xFF;
  uint32_t pressed_at = 0;
  bool long_sent = false;

  void Poll() { state = (state << 1) | digitalReadFast(pin); }
  bool pressed() const { return state == 0x00; }
  bool just_pressed() const { return state == 0x80; }
  bool released() const { return state == 0x7F; }
};

struct Encoder {
  uint8_t pin_a, pin_b;
  bool reversed = false;
  uint8_t sa = 0xFF, sb = 0xFF;
  int32_t last_dir = 0;
  int32_t accel = 0;
  static constexpr int32_t kAccelDec = 16;
  static constexpr int32_t kAccelInc = 208;
  static constexpr int32_t kAccelMax = 16 << 8;

  int32_t Poll() {
    sa = (sa << 1) | digitalReadFast(pin_a);
    sb = (sb << 1) | digitalReadFast(pin_b);
    if (accel) {
      accel -= kAccelDec;
      if (accel < 0) accel = 0;
    }
    int32_t i = 0;
    const uint8_t a = sa & 0x03, b = sb & 0x03;
    if (a == 0x02 && b == 0x00) i = 1;
    else if (b == 0x02 && a == 0x00) i = -1;
    if (!i) return 0;
    if (reversed) i = -i;
    if (i != last_dir) accel = 0;
    else if ((accel += kAccelInc) > kAccelMax) accel = kAccelMax;
    last_dir = i;
    return i + i * (accel >> 8);
  }
};

Button buttons[4];
Encoder enc[2];
uint32_t ticks = 0;
uint8_t held_mask = 0;

constexpr int kQueueLen = 32;
Event queue[kQueueLen];
volatile uint8_t q_head = 0, q_tail = 0;

}

void Controls::Init(bool enc_l_reversed, bool enc_r_reversed, uint16_t hold_ms) {
  hold_ms_ = hold_ms;
  const pins::ControlPins &p = pins::ctl;
  const uint8_t bpins[4] = {p.but_left, p.but_right, p.butL, p.butR};
  for (int i = 0; i < 4; ++i) {
    buttons[i].pin = bpins[i];
    pinMode(bpins[i], INPUT_PULLUP);
  }
  enc[0].pin_a = p.encL_a; enc[0].pin_b = p.encL_b; enc[0].reversed = enc_l_reversed;
  enc[1].pin_a = p.encR_a; enc[1].pin_b = p.encR_b; enc[1].reversed = enc_r_reversed;
  for (auto &e : enc) {
    pinMode(e.pin_a, INPUT_PULLUP);
    pinMode(e.pin_b, INPUT_PULLUP);
  }
}

void Controls::Push(EvType t, Ctl c, int8_t d) {
  const uint8_t next = (q_head + 1) % kQueueLen;
  if (next == q_tail) {
    dropped_ = dropped_ + 1;
    return;
  }
  queue[q_head] = Event{t, c, d, held_mask};
  q_head = next;
}

void FASTRUN Controls::Poll() {
  ++ticks;
  uint8_t mask = 0;
  for (int i = 0; i < 4; ++i) {
    // Debounce all buttons and note which ones are pressed.
    buttons[i].Poll();
    if (buttons[i].pressed()) mask |= 1u << i;
  }
  held_mask = mask;

  for (int i = 0; i < 4; ++i) {
    // Report press, long press and release as events.
    // A long press is reported as soon as the hold time is reached.
    Button &b = buttons[i];
    const Ctl c = static_cast<Ctl>(i);
    if (b.just_pressed()) {
      b.pressed_at = ticks;
      b.long_sent = false;
      Push(EvType::kDown, c, 0);
    } else if (b.pressed() && !b.long_sent && ticks - b.pressed_at >= hold_ms_) {
      b.long_sent = true;
      Push(EvType::kLongPress, c, 0);
    } else if (b.released()) {
      Push(b.long_sent ? EvType::kRelease : EvType::kPress, c, 0);
    }
  }

  // Report encoder turns.
  const int32_t dl = enc[0].Poll();
  if (dl) Push(EvType::kTurn, Ctl::kEncL, (int8_t)dl);
  const int32_t dr = enc[1].Poll();
  if (dr) Push(EvType::kTurn, Ctl::kEncR, (int8_t)dr);
}

bool Controls::Next(Event &ev) {
  // Take the oldest event from the queue.
  if (q_tail == q_head) return false;
  noInterrupts();
  ev = queue[q_tail];
  q_tail = (q_tail + 1) % kQueueLen;
  interrupts();
  return true;
}

bool Controls::held(Ctl c) {
  return held_mask & (1u << static_cast<uint8_t>(c));
}

}
