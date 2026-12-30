// isochron – when a bank is written to flash
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Writing to flash briefly stops the processor, which would make the clock
// stumble. A stable clock comes first, so while the clock runs a save only
// goes into RAM ("Saved – stored at stop"). The flash write follows as soon
// as the clock stops or pauses. If the power fails before that, only this
// Last save is lost.
#pragma once
#include <stdint.h>

namespace tt {

// What the save request led to, for the short message on the display.
enum class SaveResult : uint8_t {
  kStoredNow,       // clock stopped: written to flash straight away
  kStoredAtStop,    // clock running: kept in RAM, written when it stops
};

class SavePolicy {
 public:
  static constexpr int kNumSlots = 64;  // banks A1–H8

  // The user saved into bank 'slot' (0–63).
  SaveResult Request(int slot, bool clock_running);

  // Tell the policy whether the clock is running (call every loop).
  void SetClockRunning(bool running) { running_ = running; }

  // Is there a bank that should be written to flash now? Returns its slot,
  // or -1 if nothing is due (nothing waiting, or the clock is running).
  int ShouldWriteNow() const;

  // The flash write for 'slot' has finished.
  void Written(int slot);

  // Number of banks still waiting for the flash.
  int Pending() const;

 private:
  bool running_ = false;
  uint64_t pending_ = 0;
};

}  // namespace tt
