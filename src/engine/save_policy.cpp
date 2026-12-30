// isochron – when a bank is written to flash
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/save_policy.h"

namespace tt {

SaveResult SavePolicy::Request(int slot, bool clock_running) {
  running_ = clock_running;
  if (slot < 0 || slot >= kNumSlots) return SaveResult::kStoredNow;
  // Remember the bank either way; the flash write happens in the main loop.
  pending_ |= uint64_t{1} << slot;
  return clock_running ? SaveResult::kStoredAtStop : SaveResult::kStoredNow;
}

int SavePolicy::ShouldWriteNow() const {
  // Never touch the flash while the clock runs.
  if (running_ || pending_ == 0) return -1;
  for (int i = 0; i < kNumSlots; ++i) {
    if (pending_ & (uint64_t{1} << i)) return i;
  }
  return -1;
}

void SavePolicy::Written(int slot) {
  if (slot >= 0 && slot < kNumSlots) pending_ &= ~(uint64_t{1} << slot);
}

int SavePolicy::Pending() const {
  int n = 0;
  for (uint64_t p = pending_; p; p &= p - 1) ++n;
  return n;
}

}  // namespace tt
