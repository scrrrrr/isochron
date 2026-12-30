// isochron – connects the engine to the hardware
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Everything that changes the engine runs in one place: the edge interrupt.
// Buttons, inputs and the menus only post short commands; the edge interrupt
// carries them out in time order and writes the outputs on the exact cycle.
// The display reads a snapshot that the edge interrupt fills in.
#pragma once
#include <stdint.h>
#include "engine/clock_watch.h"
#include "engine/engine.h"
#include "engine/settings.h"
#include "engine/mod_runner.h"

namespace tt {
namespace rt {

struct Snapshot {
  Transport transport = Transport::kStopped;
  bool waiting = false;     // external clock: starts with the next pulse
  bool ext = false;
  bool ext_tempo = false;   // a tempo has been measured
  int bpm = 0;
  double pos = 0;           // beats since bar 1
  uint8_t beats_per_bar = 4;
  bool zeroed = false;
  bool high[kNumOutputs] = {};
  int16_t mv[kNumOutputs] = {};      // output voltages in millivolts (monitor)
  uint32_t rises[kNumOutputs] = {};  // counts every rising edge (for short pulses)
  int8_t eu_step[kNumOutputs] = {-1, -1, -1, -1};  // Euclid: step played last, -1 when stopped
  uint32_t steps_ahead[kNumOutputs] = {};  // steps begun, the next one counted 15 ms early (Hold Step)
  uint8_t mod_mute = 0;     // bit n: a Mute trigger has turned output n round
  // Diagnosis build only (-DTT_DIAG): TR edge interrupt -> DAC words sent, in us,
  // smallest and largest over the last 4 s.
  float diag_min_us = 0, diag_max_us = 0;
  float diag_emin_us = 0, diag_emax_us = 0;  // TR edge -> start of the edge handler
  float diag_pre_us = 0, diag_a_us = 0, diag_p_us = 0, diag_w_us = 0;  // stage maxima
  float diag_run_us = 0;  // longest run of the edge interrupt (form refresh included)
  uint32_t diag_secs = 0;  // seconds since the values started (last change of the settings)
  uint32_t diag_out_n = 0;      // responses over 15 us
  uint8_t diag_out_mask = 0;    // what else happened in their runs: 1 F edge, 2 D display, 4 Q commands
  float diag_out_us[4] = {};    // worst one: before the command, the pulse, after it, display wait
  float diag_late_us = 0;       // latest a planned edge was taken up
  char diag_late_kind = '-';    // … and what it was: e output edge, t ext timeout, r reset
  float diag_plan_us = 0, diag_snap_us = 0;  // longest PlanPending / FillSnapshot in the interrupt
  float diag_late_run_us = 0;   // the latest edge: how long its run had been going
  uint8_t diag_late_cmds = 0;   // … commands in that run (0 = woken by the timer)
  char diag_late_wake = '-';    // … k = woken by a command, t = by the timer
  float diag_mod_max_us = 0, diag_mod_avg_us = 0;  // one modulation pass (main loop), longest and average
  uint32_t diag_replans = 0;   // outputs replanned by modulation (and tempo changes by it) per second
  uint32_t diag_late10 = 0;     // output edges more than 10 us late
  // What a clock pulse waits for (see runtime.cpp)
  float diag_b_us = 0, diag_k_us = 0;    // longest TR edge -> wake-up, wake-up -> start of the run
  uint32_t diag_pre_n = 0;               // runs that held up the trigger interrupt …
  float diag_hold_us = 0;                // … the longest
  uint32_t diag_during_n = 0;            // clock pulses that came during a run
  uint32_t diag_cut_n = 0;               // edges cut short by a change of settings (not late) …
  float diag_cut_us = 0;                 // … the longest
  uint32_t diag_blk_n = 0;               // pulses that came right after a run (waited for it) …
  float diag_blk_us = 0;                 // … the longest such run
  uint32_t diag_why[5] = {};             // what those runs did: edge, planning, snapshot, settings, command
  uint32_t dropped = 0;         // commands lost to a full queue since start
  uint32_t diag_net = 0;        // safety-net wake-ups (an alarm more than 10 us overdue)
  uint32_t diag_miss = 0;       // alarms whose compare had already passed in Arm (caught)
  bool diag_final = false;      // the 60 s are over: the values above stand still
  uint32_t diag_page_s = 0;     // seconds for turning the pages
};

void Init(const Settings &s);
// External clock: the steady tempo for the display.
TempoMeter::Result ExtTempo();
// Takes over changed settings (clock, outputs, input roles, Start Mode).
// from_mod: a tempo or swing change by System › Modulation (does not restart the
// diagnosis measurement).
void PostConfig(const Settings &s, bool from_mod = false);
// Triggers at inputs with the role Rotate since the last call.
int TakeRotates();
// Modulation: settings after modulation for the outputs in 'mask'.
void PostModulated(const OutputConfig eff[kNumOutputs], uint8_t mask);
// Trigger actions per trigger source (TriggerTable in mod_runner.h).
void SetTriggerTable(const uint8_t table[kNumTrigActSources][kNumOutputs]);
// Steps begun by output n (Hold Step).
uint32_t StepCount(int n);
// Calibration: the engine stops writing the outputs (on) and writes all four again
// afterwards (off).
void HoldOutputs(bool on);
void PostStart();
void PostToggle();     // left button: start, or pause while running
void PostPause();
void PostStop();          // a second stop sets every output to 0 V
// Heartbeat part of the firmware (CV triggers, Start gate falling edge).
void CoreTick(uint32_t tick);
// Asks for a fresh snapshot; Read() returns the newest one.
void RequestSnapshot();
Snapshot Read();
// Clock check: the result for the first TR input with the role Clock;
// main loop, every 100 ms. ppqn = Ext PPQN.
// BPM Monitor: the clock check watches TR n+1 whatever its role (-1: the first input
// with the role Clock). Takes effect with the next PostConfig.
void WatchInput(int n);
const ClockWatch::View &WatchUpdate(int ppqn);
// Taps from a Tap input since the last call (timestamps in ms), up to 8.
int TakeTaps(uint32_t *ms, int max);
// Inputs for the monitor: true if TRn is high or had a trigger in the last 50 ms.
// millis() of the latest edge at TR input n (0–3).
uint32_t LastTrigMs(int n);
bool TrigLit(int n, uint32_t now_ms);
// Edge interrupt statistics for the SYS line: worst lateness before the spin (cycles).
int32_t WorstLateness();

}  // namespace rt
}  // namespace tt
