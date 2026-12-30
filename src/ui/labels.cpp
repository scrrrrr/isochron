// isochron – names of the outputs on the display
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "ui/labels.h"

#include <stdio.h>

namespace tt {

char OutputChar(int index) {
  if (index < 0 || index > 3) return '?';
  return static_cast<char>('A' + index);
}

const char* OutputName(int index, char* buf, size_t size) {
  snprintf(buf, size, "Out %c", OutputChar(index));
  return buf;
}

const char* ModSourceName(ModSource source, char* buf, size_t size) {
  const int s = static_cast<int>(source);
  const int cv = static_cast<int>(ModSource::kCv1);
  const int tr = static_cast<int>(ModSource::kTr1);
  const int out = static_cast<int>(ModSource::kOut1);
  const int in = static_cast<int>(ModSource::kInt1);
  if (s >= in && s < in + 4) {
    snprintf(buf, size, "Int %d", s - in + 1);
  } else if (s >= out && s < out + 4) {
    OutputName(s - out, buf, size);
  } else if (s >= tr && s < tr + 4) {
    snprintf(buf, size, "TR %d", s - tr + 1);
  } else if (s >= cv && s < cv + 4) {
    snprintf(buf, size, "CV %d", s - cv + 1);
  } else {
    snprintf(buf, size, "Off");
  }
  return buf;
}

}  // namespace tt
