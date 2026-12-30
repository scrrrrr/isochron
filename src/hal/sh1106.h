// isochron – the display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Derived from O_C SH1106_128x64_driver (C) 2011 Oli Kraus (u8glib sequences),
// (C) 2013 Andrew Kroll, (C) 2016 Patrick Dowling, and Phazerville's Teensy 4
// FIFO/interrupt page transfer (Paul Stoffregen, Nicholas J. Michalek). Modified.
//
// Drives the 128 × 64 pixel OLED display. Drawing happens in an
// image in memory; finished images are sent piece by piece in the
// background without holding up the outputs.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace tt {

class Sh1106 {
public:
  static constexpr int kWidth = 128;
  static constexpr int kHeight = 64;
  static constexpr int kPages = 8;
  static constexpr size_t kPageSize = 128;
  static constexpr size_t kFrameSize = kPages * kPageSize;

  // Switch the display on. column_offset and flip180 come from the calibration.
  // Pulls the display's reset line low. Called first at power-on, so the reset
  // time runs while the rest of the hardware is set up.
  static void BeginReset();
  static void Init(uint8_t column_offset, bool flip180, uint8_t contrast = 0xCF);

  // Get an empty image to draw into. nullptr = none free right now.
  static uint8_t *BeginFrame();
  // Hand over a finished image for sending.
  static void EndFrame();
  // The same, but only a part goes out: pages p0..p1 (8 rows each) and the columns of
  // 16-column blocks b0..b1 (0–7). The rest of the panel keeps what it shows. Firmware
  // mode only (otherwise the whole image goes out).
  static void EndFrameWindow(uint8_t p0, uint8_t p1, uint8_t b0, uint8_t b1);

  // Sends the next piece of the image (called by the heartbeat).
  static void Update();

  // Is the display using the line right now?
  static bool busy() { return page_state_ != 0 || piece_active_; }
  static uint32_t frames_sent() { return frames_sent_; }
  static uint32_t page_retries() { return page_retries_; }

  // Brightness 0..255 and display on/off while running. The command is sent in
  // the bus slot of the next image piece (after the DAC words), so it never
  // disturbs the outputs. It takes effect with the next frame handed over.
  static void SetContrast(uint8_t c) { pending_contrast_ = c; }
  static void SetPower(bool on) { pending_power_ = on ? 1 : 0; }

  // Firmware mode (R1): the image goes out in small pieces (a 3-byte address or
  // 16 bytes of pixels, at most about 6 µs on the line), one per heartbeat, and
  // only when no output edge is due during that time. The outputs then never
  // wait for the display, except for an edge that comes from outside (a trigger
  // or an external clock), which waits for the rest of one piece at most.
  static void SetPieceMode(bool on) { piece_mode_ = on; }
  static bool piece_mode() { return piece_mode_; }
  // Called by the outputs before they use the line: finishes a running piece.
  static void ReleaseBus();
  static volatile uint32_t last_wait;  // cycles the last ReleaseBus waited (diagnosis)

  static void PageIsr();

private:
  static bool SendPage(uint8_t index, const uint8_t *data);

  static uint8_t frames_[2][kFrameSize] __attribute__((aligned(32)));
  static volatile uint8_t write_idx_;
  static volatile bool frame_ready_;
  static volatile int8_t sending_;
  static volatile uint8_t page_;
  static volatile uint8_t page_state_;
  static volatile uint32_t frames_sent_;
  static volatile uint32_t page_retries_;
  static volatile int16_t pending_contrast_;
  static volatile int8_t pending_power_;
  static bool piece_mode_;
  static volatile bool piece_active_;
  static uint8_t sub_;
  static volatile uint8_t win_[4];
  static uint8_t cur_[4];
  static void UpdatePieces();
};

}
