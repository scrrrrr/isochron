// isochron – shared line for outputs and display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
// Derived from Phazerville OC_DAC.cpp / SH1106_128x64_driver.cpp (T4 branch),
// (C) Paul Stoffregen, Nicholas J. Michalek. Modified for isochron.
#include "hal/spi_bus.h"
#include <SPI.h>
#include "config.h"

namespace tt {
namespace spi {

void Init() {
  SPI.begin();
  SPI.beginTransaction(SPISettings(kSpiClockHz, MSBFIRST, SPI_MODE0));
  SPI.endTransaction();
  IOMUXC_SW_MUX_CTL_PAD_GPIO_B0_00 = 3;
}

void SendBlocking(const void *buf, size_t n) {
  SPI.beginTransaction(SPISettings(kSpiClockHz, MSBFIRST, SPI_MODE0));
  LPSPI4_TCR |= LPSPI_TCR_PCS(3);
  SPI.transfer(buf, nullptr, n);
  SPI.endTransaction();
}

}
}
