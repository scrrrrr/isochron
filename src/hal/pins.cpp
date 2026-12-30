// isochron – which jack is on which pin
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "hal/pins.h"

namespace tt {
namespace pins {

ControlPins ctl = kNormal;

void Init(bool flip_controls) {
  ctl = flip_controls ? kFlipped : kNormal;
}

}
}
