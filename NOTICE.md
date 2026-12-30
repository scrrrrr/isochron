# Notices

isochron – Copyright (C) 2026 alh (alh@rawmedium.org)

isochron is free software under the GNU General Public License v3 (see `LICENSE`).

isochron is a new firmware, but its hardware layer for Ornament & Crime on
Teensy 4.0 is derived from existing GPLv3 projects. As required by the
additional terms of those projects (GPLv3 section 7(b) and 7(c)), the original
copyright notices and author attributions are preserved here and in the
affected source files, and this firmware is marked as a modified, different
version.

| isochron file | Derived from | Authors |
| --- | --- | --- |
| `src/hal/sh1106.*` | O_C `SH1106_128x64_driver`, Phazerville T4 FIFO/ISR page transfer | Oli Kraus (u8glib command sequences), Andrew Kroll, Patrick Dowling, Paul Stoffregen, Nicholas J. Michalek (djphazer) |
| `src/hal/dac8565.*` | O_C `OC_DAC`, Phazerville LPSPI4 FIFO writes | Andrew Kroll, Patrick Dowling, Max Stadler (mxmxmx), Paul Stoffregen, djphazer |
| `src/hal/adc.*` | Phazerville `OC_ADC` (QTimer4 → XBAR → ADC_ETC → ADC2 → DMA) | Patrick Dowling, Max Stadler, Paul Stoffregen, djphazer |
| `src/hal/calibration.*` | O_C / Phazerville `OC_calibration`, `util_pagestorage` (storage format only) | Patrick Dowling, Tim Churches, Max Stadler |
| `src/hal/trig_in.*` | Phazerville `OC_digital_inputs` (T4 GPIO edge handling) | Patrick Dowling, djphazer |
| `src/hal/controls.*` | O_C `UI/ui_encoder.h`, `UI/ui_button.h` | Patrick Dowling |

Sources:

- Ornament & Crime: https://github.com/mxmxmx/O_C (hardware design by mxmxmx, firmware by
  Patrick Dowling, mxmxmx and Tim Churches)
- Phazerville Suite: https://github.com/djphazer/O_C-Phazerville

Everything else (clock and output engine, user interface, TICK7 font and icons)
is original work for isochron.

## Start-screen logo

The isochron logo on the start screen (`assets/isochron_logo.png`) is a finished 128 x 50 px
bitmap; `tools/gen_logo.py` converts it to `src/ui/logo_bitmap.h`. Its lettering follows the
Megrim typeface (SIL Open Font License 1.1); only the finished bitmap is part of the firmware,
not the font.

## ArduinoJson (preset files)

`third_party/ArduinoJson` is ArduinoJson 7.4.2 by Benoît Blanchon,
https://arduinojson.org, under the MIT licence (`third_party/ArduinoJson/LICENSE.txt`).

## Teensy libraries (linked into the firmware)

The firmware file (`.hex`) contains code from the Teensyduino libraries by PJRC, built from
https://github.com/PaulStoffregen/cores and the SPI, EEPROM and LittleFS libraries. Their
notices are kept here; the full licence texts are in `third_party/licenses/`. The source of
these libraries, unchanged and at the commits the firmware is built with, is in
`third_party/teensy/` (the commits are listed in its `README.md`).

| Part | Copyright | Licence |
| --- | --- | --- |
| Teensy 4 core (start-up, timing, USB, flash, `Print`) | (c) 2017 PJRC.COM, LLC | PJRC licence, MIT style (`PJRC-Teensy.txt`) |
| SPI library | (c) 2010 Cristian Maglie; Teensy version Paul Stoffregen | GNU LGPL 2.1 (or GPL 2), used under LGPL 2.1 (`LGPL-2.1.txt`) |
| EEPROM library | (c) 2006 David A. Mellis, Christopher Andrews 2015, Teensy changes Paul Stoffregen | GNU LGPL 2.1 or later (`LGPL-2.1.txt`) |
| LittleFS for Teensy | (c) 2020 Paul Stoffregen | MIT (`LittleFS-Teensy-MIT.txt`) |
| littlefs (the file system inside it) | (c) 2017 Arm Limited | BSD 3-Clause (`littlefs-BSD-3-Clause.txt`) |

The LGPL 2.1 and the MIT, PJRC and BSD licences allow these parts to be combined with
GPLv3 code (LGPL 2.1 section 3 allows the GNU GPL to be applied to the copy). Files of
the Teensy core under other licences (`WString`, `Stream`, `IPAddress`, SMalloc) are
not part of the isochron firmware: the linker leaves them out because nothing uses them. Their
source is in `third_party/teensy/cores/teensy4` with the rest of the core, under the licences
named in their own headers.

The PJRC licence asks that a build system which offers a choice of target devices also
offers similar PJRC devices; isochron builds for the Teensy 4.0 only.

The compiler's own run-time libraries (GCC libgcc and libstdc++ under the GCC Runtime
Library Exception, newlib under its BSD-style licences) are linked as usual for an
embedded program.
