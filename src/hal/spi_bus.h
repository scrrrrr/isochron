// isochron – shared line for outputs and display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The outputs and the display share the same data line. It is set up
// here. The outputs always have priority; the display gets
// the gaps in between.
#pragma once
#include <Arduino.h>

namespace tt {
namespace spi {

// Set up the line, before the DAC and display.
void Init();

// Send data and wait; at power-on only.
void SendBlocking(const void *buf, size_t n);

}
}
