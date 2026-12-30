// isochron – calibration (power-on with the right encoder held)
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The same values as the calibration of the original O_C firmware, in this order,
// after a first screen that says what is needed (Ok or Exit):
//   1. Outputs A–D at −3, +1 and +6 V (DAC): measure each with a multimeter and turn
//      the right encoder until it reads the voltage shown. The other points of the
//      table (every volt from −3 to +7 V, as O_C keeps it) are worked out from these
//      three: the DAC and the output stage are straight enough.
//   2. CV1–CV4 at 0 V (ADC zero), one step: a screen asks to unplug
//      all four inputs ("↓ Start"); then each input in turn waits for a steady reading
//      (a bar in four segments) and takes it as 0 V; the results are shown together.
//   3. CV1–CV4 scaling: output A, just calibrated, is patched into one input after
//      the other and sets eight voltages from −2 V to +5 V by itself.
//   4. Save: only "Yes" writes the record; "No" keeps the old calibration.
// The record is the one O_C and Phazerville use, so they read it as well.
//
// Controls: right encoder turn = value, right press = next step (CV scaling: start
// measuring), left press = one step back, left turn = jump between steps, long left
// press = straight to Save.
#pragma once
#include "hal/controls.h"
#include "ui/gfx.h"

namespace tt {

class CalibrationScreens {
public:
  // encoders_reversed: Setup › Encoder. Starts with the first step.
  void Begin(bool encoders_reversed);
  // Returns true once the calibration is finished (saved or not).
  bool Handle(const Event &ev, uint32_t now_ms);
  // Measuring and the voltages at the outputs; call often.
  void Poll(uint32_t now_ms);
  void Draw(Gfx &g, uint32_t now_ms) const;
  bool done() const { return done_; }

  // Step numbers (also for the host checks).
  static constexpr int kIntro = 0;      // what is needed; Ok or Exit
  static constexpr int kConnect = 1;    // connect the multimeter to OUT A
  static constexpr int kFirstDac = 2;
  static constexpr int kDacPoints = 3;   // −3, +1, +6 V
  // OUT A: its three points; OUT B–D: first "Now move the patch cable …", then the points
  static constexpr int kDacSteps = kDacPoints + 3 * (1 + kDacPoints);
  // The output and point of a DAC step; pt −1 = the screen to move the cable to it.
  static void DacStep(int step, int &ch, int &pt) {
    const int s = step - kFirstDac;
    if (s < kDacPoints) {
      ch = 0;
      pt = s;
    } else {
      ch = 1 + (s - kDacPoints) / (1 + kDacPoints);
      pt = (s - kDacPoints) % (1 + kDacPoints) - 1;
    }
  }
  static constexpr int kFirstAdc = kFirstDac + kDacSteps;
  static constexpr int kFirstScale = kFirstAdc + 1;
  static constexpr int kSave = kFirstScale + 4;
  static constexpr int kNumSteps = kSave + 1;
  int step() const { return step_; }

private:
  void Go(int step);
  void SetOutputs();
  void StartScale(uint32_t now_ms);
  static void FillDacTable(int ch);  // the points between and above the three measured
  int step_ = 0;
  bool reversed_ = false;
  bool done_ = false;
  bool save_yes_ = false;      // Save pressed (for the text after it)
  // Values taken although worse than planned (Accept), per CV input: 0 V, scaling. The
  // Save question then starts on No, else on Yes.
  bool poor_zero_[4] = {}, poor_scale_[4] = {};
  int8_t turn_dir_ = 0;        // output screens: the way the right encoder was turned last (−1 left, +1 right)
  uint32_t turn_ms_ = 0;       // … and when (the arrow stays filled shortly after)
  uint32_t finish_ms_ = 0;     // not 0: the result is shown until a right press (Restart)
  bool confirm_ = false;       // Discard pressed: "Are you sure?"
  bool Poor() const;           // a value taken anyway or a failed measurement
  bool saved_ok_ = false;
  // ADC zero: averaged raw reading
  float adc_avg_[4] = {};
  float shown_avg_[4] = {};   // the reading on the display, renewed 4 times a second
  uint32_t shown_ms_ = 0;
  // CV at 0 V (one step for all four inputs): 0 unplug screen, 1 measuring input
  // zero_in_, 2 results. An input counts as steady once the readings shown (4 a second)
  // stay within kSteadyMv for kSteadyMs; not steady after kGiveUpMs: taken anyway, "?".
  int zero_phase_ = 0, zero_in_ = 0;
  uint32_t zero_t0_ = 0;
  float zero_lo_ = 0, zero_hi_ = 0;
  float zero_val_[4] = {};  // the reading taken as 0 V, in volts against the old zero
  // CV scaling
  int scale_state_[4] = {};    // 0 not measured, 1 measuring, 2 ok, 3 failed
  int scale_point_ = 0;
  uint32_t scale_t0_ = 0;
  double scale_sum_ = 0;
  uint32_t scale_n_ = 0;
  float scale_raw_[8] = {};
  uint16_t scales_[4] = {};
  float worst_mv_[4] = {};
  uint16_t fail_scale_[4] = {};   // a failed but usable measurement: its scale …
  bool fail_usable_[4] = {};      // … and whether it may be taken anyway
  bool take_anyway_ = false;      // the choice on a failed measurement: Retest or Accept
  uint32_t zero_enter_ms_ = 0;      // CV at 0 V: when the input being measured began
  const char *problem_[4] = {"", "", "", ""};
};

}  // namespace tt
