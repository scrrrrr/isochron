// isochron – the system settings and the current state as JSON Copyright (C) 2026
// alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/system_json.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "ArduinoJson.h"
#include "engine/preset_json.h"
#include "engine/presets.h"
#include "config.h"

namespace tt {

namespace {
const char kSystemFormat[] = "isochron-system";
const char kCurrentFormat[] = "isochron-current";

void Err(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list a;
  va_start(a, fmt);
  vsnprintf(err, n, fmt, a);
  va_end(a);
}

void ScaleText(uint16_t m, char out[13]) {
  for (int i = 0; i < 12; ++i) out[i] = (m >> i) & 1u ? 'x' : '.';
  out[12] = 0;
}

int Index(const uint8_t *v, int n, long x) {
  for (int i = 0; i < n; ++i) if (v[i] == x) return i;
  return -1;
}
}  // namespace

size_t SystemToJson(const SetupPrefs &p, char *buf, size_t size) {
  char s1[13], s2[13], s3[13];
  ScaleText(p.user_scale[0], s1);
  ScaleText(p.user_scale[1], s2);
  ScaleText(p.user_scale[2], s3);
  const int w = snprintf(buf, size,
      "{\"format\":\"%s\",\"version\":%d,\"contrast\":%u,\"screen_saver_min\":%u,"
      "\"hold_ms\":%u,\"encoder\":\"%s\",\"output_leds\":%s,\"auto_close_s\":%u,\"push_turn_bpm\":%s,"
      "\"scales\":{\"user1\":\"%s\",\"user2\":\"%s\",\"user3\":\"%s\"}}",
      kSystemFormat, kSystemJsonVersion, (unsigned)p.contrast, (unsigned)kSaverMinutes[p.saver_step % kNumSaverSteps],
      (unsigned)kHoldMs[p.hold_step % kNumHoldSteps],
      p.encoder_reversed ? "reversed" : "normal", p.output_fill ? "true" : "false", (unsigned)p.close_s,
      p.push_bpm ? "true" : "false", s1, s2, s3);
  return w > 0 && (size_t)w < size ? (size_t)w : 0;
}

bool SystemFromJson(const char *text, size_t len, SetupPrefs &out, char *err, size_t err_size) {
  JsonDocument doc;
  if (deserializeJson(doc, text, len)) return Err(err, err_size, "not valid JSON"), false;
  JsonObjectConst o = doc.as<JsonObjectConst>();
  if (o.isNull()) return Err(err, err_size, "an object is needed"), false;
  if (!(o["format"] == kSystemFormat)) return Err(err, err_size, "format: \"%s\" is needed", kSystemFormat), false;
  if (!(o["version"] == kSystemJsonVersion)) return Err(err, err_size, "version: %d is needed", kSystemJsonVersion), false;
  static const char *const kKeys[] = {"format", "version", "contrast", "screen_saver_min", "hold_ms",
                                      "encoder", "output_leds", "auto_close_s", "push_turn_bpm", "scales"};
  for (JsonPairConst kv : o) {
    bool known = false;
    for (const char *k : kKeys) known |= strcmp(kv.key().c_str(), k) == 0;
    if (!known) return Err(err, err_size, "%s: unknown field", kv.key().c_str()), false;
  }
  SetupPrefs p = out;
  auto num = [&](const char *k, long &x) -> int {
    JsonVariantConst v = o[k];
    if (v.isNull()) return 0;
    if (!v.is<long>() || v.is<bool>()) return -1;
    x = v.as<long>();
    return 1;
  };
  long x = 0;
  int r = num("contrast", x);
  if (r < 0 || (r && !ContrastValid(x))) return Err(err, err_size, "contrast: 10 to 100 in steps of 10"), false;
  if (r) p.contrast = (uint8_t)x;
  r = num("screen_saver_min", x);
  if (r && (r < 0 || Index(kSaverMinutes, kNumSaverSteps, x) < 0))
    return Err(err, err_size, "screen_saver_min: 10, 20, 30, 40, 50 or 60"), false;
  if (r) p.saver_step = (uint8_t)Index(kSaverMinutes, kNumSaverSteps, x);
  r = num("hold_ms", x);
  int hi = -1;
  for (int i = 0; r > 0 && i < kNumHoldSteps; ++i) if (kHoldMs[i] == x) hi = i;
  if (r && hi < 0) return Err(err, err_size, "hold_ms: 300, 400, 500, 600, 800 or 1000"), false;
  (void)hi;
  r = num("auto_close_s", x);
  if (r < 0 || (r && x != 0 && (x < kMinCloseS || x > kMaxCloseS)))
    return Err(err, err_size, "auto_close_s: 0 or %d to %d", kMinCloseS, kMaxCloseS), false;
  if (r) p.close_s = (uint8_t)x;
  JsonVariantConst e = o["encoder"];
  if (!e.isNull()) {
    if (e == "normal") p.encoder_reversed = 0;
    else if (e == "reversed") p.encoder_reversed = 1;
    else return Err(err, err_size, "encoder: \"normal\" or \"reversed\""), false;
  }
  JsonVariantConst b = o["output_leds"];
  if (!b.isNull()) {
    if (!b.is<bool>()) return Err(err, err_size, "output_leds: true or false"), false;
    p.output_fill = b.as<bool>() ? 1 : 0;
  }
  b = o["push_turn_bpm"];
  if (!b.isNull()) {
    if (!b.is<bool>()) return Err(err, err_size, "push_turn_bpm: true or false"), false;
    p.push_bpm = b.as<bool>() ? 1 : 0;
  }
  JsonVariantConst sc = o["scales"];
  if (!sc.isNull()) {
    JsonObjectConst so = sc.as<JsonObjectConst>();
    if (so.isNull()) return Err(err, err_size, "scales: an object is needed"), false;
    static const char *const kScaleKeys[] = {"user1", "user2", "user3"};
    for (JsonPairConst kv : so) {
      int k = -1;
      for (int i = 0; i < 3; ++i) if (strcmp(kv.key().c_str(), kScaleKeys[i]) == 0) k = i;
      if (k < 0) return Err(err, err_size, "scales.%s: unknown field", kv.key().c_str()), false;
      const char *t = kv.value().is<const char *>() ? kv.value().as<const char *>() : nullptr;
      if (!t || strlen(t) != 12) return Err(err, err_size, "scales.%s: 12 signs, x or . from C", kScaleKeys[k]), false;
      uint16_t m = 0;
      for (int i = 0; i < 12; ++i) {
        if (t[i] == 'x') m |= (uint16_t)(1u << i);
        else if (t[i] != '.') return Err(err, err_size, "scales.%s: 12 signs, x or . from C", kScaleKeys[k]), false;
      }
      p.user_scale[k] = m;
    }
  }
  out = p;
  return true;
}

size_t CurrentToJson(const char *name, const Settings &s, int from, bool changed, char *buf, size_t size) {
  const int h = snprintf(buf, size, "{\"format\":\"%s\",\"version\":%d,\"from\":%d,\"changed\":%s,\"preset\":",
                         kCurrentFormat, kSystemJsonVersion, from, changed ? "true" : "false");
  if (h <= 0 || (size_t)h >= size) return 0;
  const size_t n = PresetToJsonLine(name, s, buf + h, size - (size_t)h - 2);
  if (!n) return 0;
  buf[h + n] = '}';
  buf[h + n + 1] = 0;
  return (size_t)h + n + 1;
}

bool CurrentFromJson(const char *text, size_t len, Settings &s, int &from, char *err, size_t err_size) {
  JsonDocument doc;
  if (deserializeJson(doc, text, len)) return Err(err, err_size, "not valid JSON"), false;
  JsonObjectConst o = doc.as<JsonObjectConst>();
  if (o.isNull()) return Err(err, err_size, "an object is needed"), false;
  if (!(o["format"] == kCurrentFormat)) return Err(err, err_size, "format: \"%s\" is needed", kCurrentFormat), false;
  if (!(o["version"] == kSystemJsonVersion)) return Err(err, err_size, "version: %d is needed", kSystemJsonVersion), false;
  for (JsonPairConst kv : o) {
    const char *k = kv.key().c_str();
    if (strcmp(k, "format") && strcmp(k, "version") && strcmp(k, "from") && strcmp(k, "changed") && strcmp(k, "preset"))
      return Err(err, err_size, "%s: unknown field", k), false;
  }
  long f = 0;
  JsonVariantConst fv = o["from"];
  if (!fv.isNull()) {
    if (!fv.is<long>() || fv.is<bool>() || fv.as<long>() < 0 || fv.as<long>() > kLastFactorySlot)
      return Err(err, err_size, "from: 0 to %d", kLastFactorySlot), false;
    f = fv.as<long>();
  }
  JsonVariantConst pv = o["preset"];
  if (pv.isNull() || !pv.is<JsonObjectConst>()) return Err(err, err_size, "preset: a preset is needed"), false;
  static char inner[kPresetJsonInputMax] TT_BIGMEM;
  const size_t n = serializeJson(pv, inner, sizeof inner);
  if (!n || n >= sizeof inner) return Err(err, err_size, "preset: too long"), false;
  char name[kPresetNameLen + 1];
  char e2[96];
  Settings t = s;
  if (!PresetFromJson(inner, n, name, t, e2, sizeof e2)) return Err(err, err_size, "preset.%s", e2), false;
  s = t;
  from = (int)f;
  return true;
}

}  // namespace tt
