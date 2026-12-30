// isochron – connects the engine to the hardware
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "app/isochron/runtime.h"
#include <Arduino.h>
#include "hal/adc.h"
#include "hal/calibration.h"
#include "hal/core.h"
#include "hal/dac8565.h"
#include "hal/sh1106.h"
#include "hal/edge_timer.h"
#include "hal/time64.h"
#include "hal/trig_in.h"
#include "engine/mod_runner.h"

namespace tt {
namespace rt {

namespace {

enum class Cmd : uint8_t { kToggle, kStart, kPause, kStop, kStopInput, kReset, kExtPulse, kTrigger, kSnapshot,
                           kModAction, kModGates };
struct Command { Cmd cmd; uint8_t arg; Cycles t; };

constexpr int kQueueLen = 32;
Command queue[kQueueLen];
volatile uint8_t q_head = 0, q_tail = 0;

Engine engine;
// Settings handed over by the main loop (copied under a very short lock).
ClockSettings pending_clock;
OutputConfig pending_out[kNumOutputs];
volatile bool pending_config = false;
volatile bool pending_deferred = false;
// Input roles, read by the trigger interrupt (single bytes).
volatile InputRole tr_role[kNumTrigIn];
volatile InputRole cv_role[kNumCvIn];
volatile StartMode start_mode = kDefaultStartMode;
volatile ClockSource source = ClockSource::kInt;

Snapshot snap;
// Clock check: pulses at the first input with the role Clock, whatever
// the clock source.
ClockWatch watch;
volatile int8_t watch_in = -1;
volatile int8_t watch_forced = -1;  // BPM Monitor: this input, whatever its role
void SetWatchInput() {
  int8_t in = watch_forced;
  for (int n = 0; n < kNumTrigIn && in < 0; ++n)
    if (tr_role[n] == InputRole::kClock) in = (int8_t)n;
  if (in != watch_in) {
    watch_in = in;
    watch.Reset();
  }
}
volatile bool snap_wanted = false;
bool prev_high[kNumOutputs] = {};
uint32_t rises[kNumOutputs] = {};

volatile uint32_t tap_ms[8];
volatile uint8_t tap_head = 0, tap_tail = 0;
volatile uint32_t last_trig_ms[kNumTrigIn] = {};
volatile int32_t rotate_count = 0;   // Rotate input triggers, taken by the main loop
volatile int32_t worst_late = 0;
// Modulation: settings after modulation from the main loop, one output at a time (bit
// n of pending_mod_mask), and the trigger actions per source.
OutputConfig pending_mod[kNumOutputs];
volatile uint8_t pending_mod_mask = 0;
volatile uint8_t act_table[kNumTrigActSources][kNumOutputs] = {};
// Posts the edge actions of trigger source 'src' (0–3 TR, 4–7 CV) at time t.
void PostQuiet(Cmd c, uint8_t arg, Cycles t);
// Hold my beer. Don't drop it.
volatile uint32_t q_dropped = 0;  // commands lost to a full queue
void PostActions(int src, Cycles t) {
  for (int o = 0; o < kNumOutputs; ++o) {
    const uint8_t m = act_table[src][o] & (uint8_t)~kGateActionBits;
    for (int a = 0; m >> a; ++a)
      if (m >> a & 1u) PostQuiet(Cmd::kModAction, (uint8_t)(o | a << 2), t);
  }
}

// Puts a command into the queue (from any context) and wakes the edge interrupt.
void PostQuiet(Cmd c, uint8_t arg, Cycles t);
void Post(Cmd c, uint8_t arg, Cycles t) {
  PostQuiet(c, arg, t);
  EdgeTimer::Kick();
}
// The same without waking it (several commands from one trigger, one wake-up).
void PostQuiet(Cmd c, uint8_t arg, Cycles t) {
  uint32_t primask;
  asm volatile("mrs %0, primask" : "=r"(primask));
  __disable_irq();
  const uint8_t next = (q_head + 1) % kQueueLen;
  if (next != q_tail) {
    queue[q_head] = {c, arg, t};
    q_head = next;
  } else {
    ++q_dropped;
  }
  if (!(primask & 1)) __enable_irq();
}


volatile bool hold_outputs = false;  // calibration: the outputs belong to its screens
volatile bool force_write = false;   // after it: write all four once, changed or not

void FASTRUN WriteOutputs() {
  if (hold_outputs) return;
  const bool forced = force_write;
  force_write = false;
  if (!engine.TakeDirty() && !forced) return;
  for (int n = 0; n < kNumOutputs; ++n) {
    Dac8565::Set(n, Calibration::MillivoltsToDac(n, engine.mv(n)));
    const bool h = engine.high(n);
    if (h && !prev_high[n]) ++rises[n];
    prev_high[n] = h;
  }
  Dac8565::WriteNow();
}

void FASTRUN Apply(const Command &c) {
  switch (c.cmd) {
    case Cmd::kToggle:
      if (engine.clock().transport() == Transport::kPlaying) engine.Pause(c.t);
      else engine.Start(c.t);
      break;
    case Cmd::kStart: engine.Start(c.t); break;
    case Cmd::kPause: engine.Pause(c.t); break;
    case Cmd::kStop: engine.Stop(c.t); break;
    case Cmd::kStopInput:  // a Stop input never zeroes the outputs
      if (engine.clock().transport() != Transport::kStopped) engine.Stop(c.t);
      break;
    case Cmd::kReset: engine.Reset(c.t); break;
    case Cmd::kExtPulse:
      engine.ExtPulse(c.t);
      break;
    case Cmd::kTrigger: engine.Trigger(c.arg, c.t); break;
    case Cmd::kSnapshot: snap_wanted = true; break;
    case Cmd::kModAction: engine.ModAction(c.arg & 3, (TriggerAction)(c.arg >> 2), c.t); break;
    case Cmd::kModGates: engine.ModGates(c.arg & 3, (uint8_t)(c.arg >> 2), c.t); break;
  }
}

void FillSnapshot(Cycles now) {
  snap.dropped = q_dropped;
  const Clock &k = engine.clock();
  snap.transport = k.transport();
  snap.waiting = k.waiting_for_pulse();
  snap.ext = k.settings().source == ClockSource::kExt;
  snap.ext_tempo = k.ext_has_tempo();
  snap.bpm = k.display_bpm();
  snap.pos = k.PosAt(now);
  snap.beats_per_bar = k.settings().beats_per_bar;
  snap.zeroed = engine.zeroed();
  for (int n = 0; n < kNumOutputs; ++n) {
    snap.high[n] = engine.high(n);
    snap.mv[n] = engine.mv(n);
    snap.rises[n] = rises[n];
    snap.eu_step[n] = (int8_t)engine.euclid_step(n);
    snap.steps_ahead[n] = engine.step_count_ahead(n, now, (uint32_t)(kHoldAheadSeconds * 1e6));
  }
  snap.mod_mute = 0;
  for (int n = 0; n < kNumOutputs; ++n) snap.mod_mute |= (uint8_t)(engine.mod_muted(n) << n);
}

// The edge interrupt: commands first (in order), then every edge that is due,
// each on its exact cycle; finally the alarm for the next one.

// Planning ahead after the DAC write, one output at a time, the most urgent first;
// an edge that falls due meanwhile goes out before the rest is planned.
static void FASTRUN PlanServing(uint32_t run0) {
  (void)run0;
  for (int guard = 0; guard < 16 && engine.PlanOne(); ++guard) {
    const Cycles now = Time::Now();
    const Cycles e = engine.NextFiringTime();
    if (e == kNever || e - now > (Cycles)EdgeTimer::kLeadCycles) continue;
    if (e > now) EdgeTimer::SpinUntil(e);
    engine.Process(e > now ? e : now, true, false);
    WriteOutputs();
  }
  engine.PlanPending();
}

// Room for new settings or modulation before the next planned edge (60 us): taking them
// over and planning the output anew takes up to about 47 us.
constexpr Cycles kWorkGapCycles = (Cycles)F_CPU / 100000 * 6;
static inline bool FASTRUN WorkGap() {
  const Cycles nf = engine.NextFiringTime();
  return nf == kNever || nf - Time::Now() >= kWorkGapCycles;
}

// A change by modulation takes effect this long after it is taken over (50 us), so the
// plan is ready before its first edge: a pulse cut short by the change, or the first
// step of the new rhythm, is never due while the output is still being planned .
constexpr Cycles kReplanLeadCycles = (Cycles)F_CPU / 20000;

void FASTRUN EdgeHandler() {
  for (int guard = 0; guard < 64; ++guard) {
    // R1: new settings and modulation are taken over only in a gap of at least
    // kWorkGapCycles before the next planned edge; otherwise they wait for a later run,
    // after that edge.
    const bool gap = WorkGap();
    if (gap && pending_config) {
      engine.Configure(pending_clock, pending_out, Time::Now(), false, pending_deferred);
      pending_config = false;
      pending_deferred = false;
    }
    if (gap && pending_mod_mask) {
      const uint8_t m = pending_mod_mask;
      pending_mod_mask = 0;
      const Cycles t = Time::Now();
      for (int n = 0; n < kNumOutputs; ++n)
        if (m >> n & 1u) engine.Modulate(n, pending_mod[n], t);
    }
    while (q_tail != q_head) {
      const Command c = queue[q_tail];
      q_tail = (q_tail + 1) % kQueueLen;
      engine.Process(c.t, true, false);  // everything due before the command happens first
      Apply(c);
      engine.Process(c.t, true, false);
    }
    WriteOutputs();
    PlanServing(0);  // planning ahead only after the DAC has its words
    const Cycles now = Time::Now();
    const Cycles next = engine.NextEventTime();
    if (next != kNever && next - now <= (Cycles)EdgeTimer::kLeadCycles) {
      if (next > now) EdgeTimer::SpinUntil(next);
      const int32_t late = EdgeTimer::last_lateness();
      if (late > worst_late) worst_late = late;
      engine.Process(next > now ? next : now, true);
      WriteOutputs();
      PlanServing(0);
      continue;
    }
    if (snap_wanted) {
      FillSnapshot(now);
      snap_wanted = false;
    }
    if ((pending_config || pending_mod_mask) && WorkGap()) continue;
    EdgeTimer::Arm(next);
    return;
  }
  EdgeTimer::Arm(engine.NextEventTime());
}

// Trigger interrupt: every rising edge at TR1–TR4, with its exact time.
void FASTRUN OnTrigEdge(int n, uint32_t stamp) {
  const Cycles t = Time::Extend(stamp);
  last_trig_ms[n] = millis();
  // The clock pulse first (it moves the most outputs), then the Mode Trigger
  // outputs, which listen to their Source whatever the input's role; one
  // wake-up of the edge interrupt for all of it.
  if (tr_role[n] == InputRole::kClock && source == ClockSource::kExt) PostQuiet(Cmd::kExtPulse, 0, t);
  PostQuiet(Cmd::kTrigger, (uint8_t)n, t);
  PostActions(n, t);
  switch (tr_role[n]) {
    case InputRole::kClock: break;
    case InputRole::kStart: PostQuiet(Cmd::kStart, 0, t); break;
    case InputRole::kStop: PostQuiet(Cmd::kStopInput, 0, t); break;
    case InputRole::kReset: PostQuiet(Cmd::kReset, 0, t); break;
    case InputRole::kRotate: ++rotate_count; break;
    case InputRole::kTap: {
      const uint8_t next = (tap_head + 1) % 8;
      if (next != tap_tail) {
        tap_ms[tap_head] = millis();
        tap_head = next;
      }
      break;
    }
    default: break;
  }
  EdgeTimer::Kick();
  if (n == watch_in) watch.Add(t);
}

}  // namespace

void Init(const Settings &s) {
  engine.Init((double)F_CPU_ACTUAL);
  engine.SetReplanLead(kReplanLeadCycles);
  for (int n = 0; n < kNumTrigIn; ++n) tr_role[n] = s.tr_role[n];
  SetWatchInput();
  for (int n = 0; n < kNumCvIn; ++n) cv_role[n] = s.cv_role[n];
  start_mode = s.start_mode;
  source = s.clock.source;
  engine.Configure(s.clock, s.out, Time::Now());
  EdgeTimer::Init(EdgeHandler);
  TrigIn::SetEdgeCallback(OnTrigEdge);
  EdgeTimer::Kick();
}


void PostConfig(const Settings &s, bool from_mod) {
  for (int n = 0; n < kNumTrigIn; ++n) tr_role[n] = s.tr_role[n];
  SetWatchInput();
  for (int n = 0; n < kNumCvIn; ++n) cv_role[n] = s.cv_role[n];
  start_mode = s.start_mode;
  source = s.clock.source;
  noInterrupts();
  pending_clock = s.clock;
  for (int n = 0; n < kNumOutputs; ++n) pending_out[n] = s.out[n];
  pending_deferred = from_mod && (!pending_config || pending_deferred);
  pending_config = true;
  pending_mod_mask = 0;
  interrupts();
  EdgeTimer::Kick();
}

TempoMeter::Result ExtTempo() { return engine.clock().DisplayTempo(Time::Now()); }

int TakeRotates() {
  noInterrupts();
  const int n = rotate_count;
  rotate_count = 0;
  interrupts();
  return n;
}

void PostStart() { Post(Cmd::kStart, 0, Time::Now()); }
void PostToggle() { Post(Cmd::kToggle, 0, Time::Now()); }
void PostPause() { Post(Cmd::kPause, 0, Time::Now()); }
void PostStop() { Post(Cmd::kStop, 0, Time::Now()); }

void FASTRUN CoreTick(uint32_t tick) {
  (void)tick;
  if (EdgeTimer::Overdue()) EdgeTimer::Kick();  // safety net, should never be needed
  // CV1–CV4 as trigger sources for Mode Trigger: on from 1.5 V, off below 1.0 V.
  // A CV input can also take a switching role (Start, Stop, Reset, Rotate, Tap);
  // it stays a modulation source as well.
  static bool cv_on[kNumCvIn] = {};
  for (int ch = 0; ch < kNumCvIn; ++ch) {
    const float v = Calibration::AdcToVolts(ch, Adc::value(ch));
    if (!cv_on[ch] && v > 1.5f) {
      cv_on[ch] = true;
      const Cycles t = Time::Now();
      PostActions(4 + ch, t);
      Post(Cmd::kTrigger, (uint8_t)(4 + ch), t);
      switch (cv_role[ch]) {
        case InputRole::kStart: Post(Cmd::kStart, 0, t); break;
        case InputRole::kStop: Post(Cmd::kStopInput, 0, t); break;
        case InputRole::kReset: Post(Cmd::kReset, 0, t); break;
        case InputRole::kRotate: noInterrupts(); ++rotate_count; interrupts(); break;
        case InputRole::kTap: {
          noInterrupts();
          const uint8_t next = (tap_head + 1) % 8;
          if (next != tap_tail) {
            tap_ms[tap_head] = millis();
            tap_head = next;
          }
          interrupts();
          break;
        }
        default: break;
      }
    } else if (cv_on[ch] && v < 1.0f) {
      cv_on[ch] = false;
      if (cv_role[ch] == InputRole::kStart && start_mode == StartMode::kGate)
        Post(Cmd::kStopInput, 0, Time::Now());
    }
  }
  // Modulation: Hold, Fill and Ratchet act while their source is high (TR gate, CV over 1.5 V).
  static uint8_t gates_sent[kNumOutputs] = {};
  for (int o = 0; o < kNumOutputs; ++o) {
    uint8_t m = 0;
    for (int src = 0; src < kNumTrigActSources; ++src) {
      const uint8_t a = act_table[src][o] & kGateActionBits;
      if (a && (src < kNumTrigIn ? TrigIn::gate(src) : cv_on[src - kNumTrigIn])) m |= a;
    }
    const uint8_t g = (m >> (int)TriggerAction::kHold & 1u ? Engine::kGateHold : 0) |
                      (m >> (int)TriggerAction::kFill & 1u ? Engine::kGateFill : 0) |
                      (m >> (int)TriggerAction::kRatchet & 1u ? Engine::kGateRatchet : 0);
    if (g != gates_sent[o]) {
      gates_sent[o] = g;
      Post(Cmd::kModGates, (uint8_t)(o | g << 2), Time::Now());
    }
  }
  // Start Mode Gate: the falling edge at a Start input stops (back to bar 1).
  static bool was_high[kNumTrigIn] = {};
  for (int n = 0; n < kNumTrigIn; ++n) {
    const bool h = TrigIn::gate(n);
    if (was_high[n] && !h && tr_role[n] == InputRole::kStart && start_mode == StartMode::kGate)
      Post(Cmd::kStopInput, 0, Time::Now());
    was_high[n] = h;
  }
}

void PostModulated(const OutputConfig eff[kNumOutputs], uint8_t mask) {
  if (!mask) return;
  noInterrupts();
  for (int n = 0; n < kNumOutputs; ++n)
    if (mask >> n & 1u) pending_mod[n] = eff[n];
  pending_mod_mask |= mask;
  interrupts();
  EdgeTimer::Kick();
}

void SetTriggerTable(const uint8_t table[kNumTrigActSources][kNumOutputs]) {
  noInterrupts();
  for (int s = 0; s < kNumTrigActSources; ++s)
    for (int n = 0; n < kNumOutputs; ++n) act_table[s][n] = table[s][n];
  interrupts();
}

uint32_t StepCount(int n) { return engine.step_count(n); }

void HoldOutputs(bool on) {
  hold_outputs = on;
  if (!on) {
    force_write = true;
    EdgeTimer::Kick();
  }
}

void WatchInput(int n) { watch_forced = (int8_t)(n >= 0 && n < kNumTrigIn ? n : -1); }

const ClockWatch::View &WatchUpdate(int ppqn) {
  return watch.Update(Time::Now(), (double)F_CPU_ACTUAL, ppqn);
}

void RequestSnapshot() { Post(Cmd::kSnapshot, 0, Time::Now()); }

Snapshot Read() {
  noInterrupts();
  const Snapshot s = snap;
  interrupts();
  return s;
}

int TakeTaps(uint32_t *ms, int max) {
  int n = 0;
  while (tap_tail != tap_head && n < max) {
    ms[n++] = tap_ms[tap_tail];
    tap_tail = (tap_tail + 1) % 8;
  }
  return n;
}

uint32_t LastTrigMs(int n) { return last_trig_ms[n]; }

bool TrigLit(int n, uint32_t now_ms) {
  return TrigIn::gate(n) || now_ms - last_trig_ms[n] < 50;
}

int32_t WorstLateness() { return worst_late; }

}  // namespace rt
}  // namespace tt
