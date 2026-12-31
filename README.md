# isochron

Clock, rhythm and modulation firmware for the uO_C Eurorack module with a Teensy 4.0.

isochron turns a uO_C into a master clock with four outputs. Each output can generate a clock,
a rhythm, an LFO, an envelope or a melody, all in time with one another. Eight inputs (TR1–TR4,
CV1–CV4) start, stop and reset the clock, follow an external clock or move any setting.

isochron runs on the Teensy 4.0 only; it does not run on the Teensy 3.2.

- Product page, firmware download and web editor: https://www.rawmedium.org/isochron/
- Source code: https://github.com/scrrrrr/isochron
- Support: isochron@rawmedium.org · Discord: clddstllr

## Install

Download the firmware ZIP from the product page and write the .hex file to the Teensy with the
free Teensy Loader from PJRC (https://www.pjrc.com/teensy/loader.html). Take the module out of
the case first: never connect USB while the module sits in a powered case.

## Build

You need the ARM compiler `arm-none-eabi-gcc` (the Arm GNU Toolchain) in your PATH and `make`.
Everything else is in this folder: the PJRC Teensy libraries in `third_party/teensy` and
ArduinoJson 7.4.2 in `third_party/ArduinoJson`.

```
make
# -> build/isochron.hex
```

The released firmware is built with GCC 13.2.1. Other versions build it too; the result is then
not byte for byte the same.

The web editor is one HTML file, built with Python 3:

```
cd tools/editor/app && python3 build.py
# -> tools/editor/app/dist/isochron-editor.html
```

Some sources are generated and kept in the repository; their generators are in `tools/`:

| File | Generator | Input |
| --- | --- | --- |
| `src/ui/font_data.h` | `tools/export_font.py` | `tools/glyphs.py`, `tools/glyphs10.py` |
| `src/ui/logo_bitmap.h` | `tools/gen_logo.py` | `assets/isochron_logo.png` |
| `src/ui/frame_pattern.h` | `tools/gen_frame_pattern.py` | `assets/frame_pattern.png` |
| `src/engine/fastmath.cpp` | `tools/gen_costab.py` | – |
| `tools/editor/app/src/model.js` | `tools/editor/gen_model.sh` (compiles `tools/editor/gen_model.cpp` with the engine for the computer) | the firmware sources |

## Layout

| Path | Content |
| --- | --- |
| `src/hal/` | Hardware layer: pins, shared SPI bus, DAC8565, SH1106 display, ADC, trigger inputs, controls, calibration |
| `src/engine/` | Clock, outputs, rhythms, curves, quantiser, modulation, presets, settings, editor link |
| `src/ui/` | Drawing, fonts, icons and the special screens |
| `src/app/isochron/` | The firmware: main loop, menus, calibration |
| `tools/editor/app/` | The web editor |
| `tools/` | Generators of the font, the logo, the frame pattern and the cos table |
| `third_party/` | ArduinoJson, the PJRC Teensy libraries and the licence texts |

## Licence

Copyright (C) 2026 alh (alh@rawmedium.org)

isochron is free software under the GNU General Public License, version 3 – see `LICENSE`.

isochron builds on Ornament & Crime (O_C) by Patrick Dowling, mxmxmx and Tim Churches, and on
the Phazerville Suite by djphazer. Parts of the hardware layer are derived from them; see
`NOTICE.md` for the attributions and the licences of the Teensy libraries.

isochron is an independent, non-commercial project with no affiliation with or endorsement
from the makers of the uO_C or Ornament & Crime.
