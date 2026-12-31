// isochron – presets as JSON text
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/preset_json.h"
#include "engine/mod_runner.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "ArduinoJson.h"  // third_party/ArduinoJson, MIT licence

namespace tt {

namespace {

const char kFormat[] = "isochron-preset";

// Words in the file. Case and spaces do not matter when reading.
const char *const kSourceWords[] = {"Int", "Ext"};
const char *const kExtStartWords[] = {"Auto", "Manual"};
const char *const kResetWords[] = {"Now", "Next Beat", "Next Bar"};
const char *const kStartModeWords[] = {"Gate", "Trigger"};
const char *const kRangeWords[] = {"0 to 5 V", "-3 to 3 V", "-3 to 6 V", "0 to 6 V"};
const char *const kTrigSourceWords[] = {"TR1", "TR2", "TR3", "TR4", "CV1", "CV2", "CV3", "CV4"};
// WaveShape order; values 1 and 2 are not shapes and match no word.
const char *const kShapeWords[] = {"Pulse", "\x01", "\x01", "Soft Pulse", "Triangle", "Trapezoid",
                                   "Sine", "Arch", "Exp Env", "Log Env", "S&H", "Smooth Random"};
const char *const kModeWords[] = {"Clock", "Euclidean", "External Trigger", "Start", "Stop", "Gate", "Off", "Bar Trigger", "Step"};
// Modulation: sources, Hold.
const char *const kModSourceWords[] = {"Off",  "CV1",  "CV2",  "CV3",  "CV4",  "TR1",  "TR2",  "TR3",  "TR4",
                                       "OutA", "OutB", "OutC", "OutD", "Int1", "Int2", "Int3", "Int4"};
const char *const kHoldWords[] = {"Track", "Step", "Bar"};
// TR roles (InputRole order): kMod is written "Local". Preset + and Preset − are not
// offered and match no word.
const char *const kRoleWords[] = {"Clock", "Start", "Stop", "Reset", "Rotate", "Tap", "\x01", "\x01", "Local"};
// CV roles (InputRole order): every switching role, no Clock; kMod is "Mod".
const char *const kCvRoleWords[] = {"Clock", "Start", "Stop", "Reset", "Rotate", "Tap", "\x01", "\x01", "Mod"};
const char kOutputIds[] = "ABCD";

bool Same(const char *a, const char *b) {
  for (;;) {
    while (*a == ' ') ++a;
    while (*b == ' ') ++b;
    if (!*a || !*b) return !*a && !*b;
    if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    ++a, ++b;
  }
}

// Division and ratio labels in plain ASCII: "×4" → "x4", "÷4/3" → "/4/3".
void AsciiLabel(const char *label, char *out, size_t size) {
  size_t n = 0;
  for (const unsigned char *p = (const unsigned char *)label; *p && n + 1 < size; ++p) {
    if (p[0] == 0xC3 && p[1] == 0x97) out[n++] = 'x', ++p;
    else if (p[0] == 0xC3 && p[1] == 0xB7) out[n++] = '/', ++p;
    else out[n++] = (char)*p;
  }
  out[n] = 0;
}

bool SameLabel(const char *text, const char *label) {
  char a[24], b[24];
  AsciiLabel(text, a, sizeof a);
  AsciiLabel(label, b, sizeof b);
  for (char *p = a; *p; ++p) if (*p == 'X') *p = 'x';
  return Same(a, b);
}

// Index of the entry whose label reads as 'label' (ASCII, see AsciiLabel), or 'fallback'.
template <typename T>
int LabelIndex(const T *table, int n, const char *label, int fallback) {
  for (int i = 0; i < n; ++i)
    if (SameLabel(label, table[i].label)) return i;
  return fallback;
}

}  // namespace

// The values a field takes when a file leaves it out, frozen for format
// version 1. They stay as they are when the factory settings change, so a stored preset always reads the same. The list in flash
// leaves out what equals these values. Only the preset part is set.
void PresetFormatDefaults(Settings &t) {
  ClockSettings &c = t.clock;
  c.bpm = 120;
  c.source = ClockSource::kInt;
  c.ppqn_index = 4;
  c.ratio_index = (uint8_t)LabelIndex(kExtRatios, kNumExtRatios, "x1", 3);
  c.ext_start = ExtStart::kAuto;
  c.beats_per_bar = 4;
  c.swing = 50;
  c.swing_grid = (uint8_t)LabelIndex(kSwingGrids, kNumSwingGrids, "1/16", 2);
  c.reset = ResetTiming::kNow;
  static const char *const kDiv[kNumOutputs] = {"x1", "x2", "x4", "/4"};
  for (int n = 0; n < kNumOutputs; ++n) {
    OutputConfig &o = t.out[n];
    o.mode = n == 3 ? OutputMode::kBarTrigger : OutputMode::kClock;
    o.division = (uint8_t)LabelIndex(kDivisions, kNumDivisionSteps, kDiv[n], 0);
    o.phase = 0;
    o.width = 50;
    o.pulse_ms = 10;
    o.level = 100;
    o.offset = 0;
    o.range = OutRange::k0to5;
    o.trig_source = 0;
    o.trig_length = (uint8_t)LabelIndex(kTrigLengths, kNumTrigLengths, "1/4", 2);
    o.mute = false;
    o.steps = 8;
    o.hits = 3;
    o.rests = 0;
    o.ghosts = 0;
    o.rotate = 0;
    o.pattern = 0x11111111u;
    o.probability = 100;
    o.shape = WaveShape::kPulse;
    o.invert = false;
    o.smooth = 0;
    o.ratchet = 1;
    o.spacing = 100;
    o.humanise = 0;
    o.cohesion = 0;
    o.scale = 0;
    o.root = 0;
    o.swing = kOutSwingGlobal;
    for (Route &r : o.mod) r = Route();
  }
  static const InputRole kTr[kNumTrigIn] = {InputRole::kClock, InputRole::kStart, InputRole::kStop, InputRole::kReset};
  for (int n = 0; n < kNumTrigIn; ++n) t.tr_role[n] = kTr[n];
  for (int n = 0; n < kNumCvIn; ++n) t.cv_role[n] = InputRole::kMod;
  t.start_mode = StartMode::kTrigger;
  t.rotate_first = 0;
  t.rotate_last = kNumOutputs - 1;
  static const IntModType kType[kNumIntMods] = {IntModType::kSine, IntModType::kTriangle,
                                                IntModType::kSteppedRandom, IntModType::kSmoothRandom};
  static const char *const kRate[kNumIntMods] = {"1 bar", "4 bars", "1/2 bar", "8 bars"};
  for (int i = 0; i < kNumIntMods; ++i) {
    t.intmod[i].type = kType[i];
    t.intmod[i].rate = (uint8_t)LabelIndex(kIntModRates, kNumIntModRates, kRate[i], 2);
    t.intmod[i].phase = 0;
    t.intmod[i].seed = 0;
  }
  for (Route &r : t.global) r = Route();
}

namespace {

class Reader {
public:
  Reader(char *err, size_t size) : err_(err), size_(size) { if (size) err[0] = 0; }
  bool ok() const { return ok_; }

  void Fail(const char *path, const char *fmt, ...) {
    if (!ok_) return;
    ok_ = false;
    if (!size_) return;
    int n = snprintf(err_, size_, "%s%s", path, *path ? ": " : "");
    if (n < 0 || (size_t)n >= size_) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err_ + n, size_ - n, fmt, ap);
    va_end(ap);
  }

  // The list in flash is read leniently. Fields a newer isochron wrote are
  // skipped (after going back to an older firmware), and so is a higher version number;
  // values are still checked. Files from outside are read strictly.
  bool lenient = false;

  // Each object may only contain the listed keys (catches typing errors).
  void OnlyKeys(JsonObjectConst o, const char *path, const char *const *keys, int n) {
    if (lenient) return;
    for (JsonPairConst kv : o) {
      bool known = false;
      for (int i = 0; i < n && !known; ++i) known = strcmp(kv.key().c_str(), keys[i]) == 0;
      if (!known) {
        char p[48];
        Path(p, sizeof p, path, kv.key().c_str());
        Fail(p, "unknown field");
      }
    }
  }

  template <typename T>
  void Int(JsonObjectConst o, const char *path, const char *key, int lo, int hi, T &out) {
    JsonVariantConst v = o[key];
    if (v.isNull() || !ok_) return;
    char p[48];
    Path(p, sizeof p, path, key);
    if (!v.is<long>() || v.is<bool>()) return Fail(p, "a whole number is needed");
    const long x = v.as<long>();
    if (x < lo || x > hi) return Fail(p, "%d to %d", lo, hi);
    out = (T)x;
  }

  // Index of the word in 'words' (only those allowed by 'allowed', if given).
  template <typename T>
  void Word(JsonVariantConst v, const char *p, const char *const *words, int n, T &out,
            bool (*allowed)(int) = nullptr) {
    if (v.isNull() || !ok_) return;
    if (!v.is<const char *>()) return Fail(p, "text in quotes is needed");
    const char *s = v.as<const char *>();
    for (int i = 0; i < n; ++i) {
      if (!Same(s, words[i])) continue;
      if (allowed && !allowed(i)) return Fail(p, "\"%s\" is not in this version", words[i]);
      out = (T)i;
      return;
    }
    Fail(p, "unknown value \"%.16s\"", s);
  }
  template <typename T>
  void Word(JsonObjectConst o, const char *path, const char *key, const char *const *words, int n, T &out,
            bool (*allowed)(int) = nullptr) {
    char p[48];
    Path(p, sizeof p, path, key);
    Word(o[key], p, words, n, out, allowed);
  }

  // Swing per output: "global", "off" or 51–75.
  void Swing(JsonObjectConst o, const char *path, const char *key, uint8_t &out) {
    JsonVariantConst v = o[key];
    if (v.isNull() || !ok_) return;
    char p[48];
    Path(p, sizeof p, path, key);
    if (v.is<const char *>()) {
      const char *s = v.as<const char *>();
      if (Same(s, "global")) out = kOutSwingGlobal;
      else if (Same(s, "off")) out = kOutSwingOff;
      else Fail(p, "\"global\", \"off\" or 51 to 75");
      return;
    }
    SwingNumber(o, path, key, kOutSwingOff + 1, out);
  }

  // A swing in percent: a whole number lo to 75, or 66.7 (anything between 66 and 67) for
  // the triplet swing of exactly 2/3.
  void SwingNumber(JsonObjectConst o, const char *path, const char *key, int lo, uint8_t &out) {
    JsonVariantConst v = o[key];
    if (v.isNull() || !ok_) return;
    char p[48];
    Path(p, sizeof p, path, key);
    if (lo > kMinSwing && v.is<const char *>()) return Fail(p, "\"global\", \"off\" or 51 to 75");
    if (!(v.is<long>() || v.is<double>()) || v.is<bool>())
      return Fail(p, lo > kMinSwing ? "\"global\", \"off\" or 51 to 75" : "%d to 75", lo);
    const double x = v.as<double>();
    if (x > 66.0 && x < 67.0) {
      out = kSwingTriplet;
      return;
    }
    if (x != (double)(long)x) return Fail(p, "a whole number or 66.7 is needed");
    if (x < lo || x > kMaxSwing) return Fail(p, lo > kMinSwing ? "\"global\", \"off\" or 51 to 75" : "%d to 75", lo);
    out = (uint8_t)x;
  }

  // Mode Step's pattern: "x" = step set, "." = not, first step first, 1–32 signs.
  void Pattern(JsonObjectConst o, const char *path, const char *key, uint32_t &out) {
    JsonVariantConst v = o[key];
    if (v.isNull() || !ok_) return;
    char p[48];
    Path(p, sizeof p, path, key);
    if (!v.is<const char *>()) return Fail(p, "text in quotes is needed");
    const char *s = v.as<const char *>();
    uint32_t m = 0;
    int i = 0;
    for (; s[i]; ++i) {
      if (i >= 32 || (s[i] != 'x' && s[i] != 'X' && s[i] != '.')) return Fail(p, "up to 32 signs x or .");
      if (s[i] != '.') m |= 1u << i;
    }
    if (!i) return Fail(p, "up to 32 signs x or .");
    out = m;
  }

  static void Path(char *p, size_t size, const char *path, const char *key) {
    snprintf(p, size, "%s%s%s", path, *path ? "." : "", key);
  }

private:
  char *err_;
  size_t size_;
  bool ok_ = true;
};

bool ModeAllowed(int) { return true; }
bool RoleAllowed(int i) {
  for (InputRole r : kV01Roles)
    if ((int)r == i) return true;
  return false;
}
bool CvRoleAllowed(int i) {
  for (InputRole r : kCvRoles)
    if ((int)r == i) return true;
  return false;
}

}  // namespace

// One preset as a JSON object (the content of a preset file).
static void FillPreset(JsonObject doc, const char *name, const Settings &s, bool compact = false) {
  char label[24];
  doc["format"] = kFormat;
  doc["version"] = kPresetJsonVersion;
  doc["name"] = name;

  const ClockSettings &c = s.clock;
  JsonObject clock = doc["clock"].to<JsonObject>();
  clock["bpm"] = c.bpm;
  clock["source"] = kSourceWords[(int)c.source];
  clock["ext_ppqn"] = kExtPpqnValues[c.ppqn_index];
  AsciiLabel(kExtRatios[c.ratio_index].label, label, sizeof label);
  clock["ext_ratio"] = (const char *)label;
  clock["ext_start"] = kExtStartWords[(int)c.ext_start];
  clock["bar"] = c.beats_per_bar;
  if (c.swing == kSwingTriplet) clock["swing"] = 66.7;
  else clock["swing"] = c.swing;
  clock["swing_grid"] = kSwingGrids[c.swing_grid % kNumSwingGrids].label;
  clock["reset"] = kResetWords[(int)c.reset];

  JsonObject inputs = doc["inputs"].to<JsonObject>();
  JsonArray tr = inputs["tr"].to<JsonArray>();
  for (int n = 0; n < kNumTrigIn; ++n) tr.add(kRoleWords[(int)s.tr_role[n]]);
  JsonArray cv = inputs["cv"].to<JsonArray>();
  for (int n = 0; n < kNumCvIn; ++n) cv.add(kCvRoleWords[(int)s.cv_role[n]]);
  inputs["start_mode"] = kStartModeWords[(int)s.start_mode];
  const char first[2] = {kOutputIds[s.rotate_first % kNumOutputs], 0};
  const char last[2] = {kOutputIds[s.rotate_last % kNumOutputs], 0};
  inputs["rotate_first"] = (const char *)first;
  inputs["rotate_last"] = (const char *)last;

  JsonArray outs = doc["outputs"].to<JsonArray>();
  // compact (the list in flash): only what differs from the factory output, since
  // missing fields read as their factory value.
  Settings fd;
  PresetFormatDefaults(fd);
  const OutputConfig *def = fd.out;
  for (int n = 0; n < kNumOutputs; ++n) {
    const OutputConfig &o = s.out[n];
    const OutputConfig &d = def[n];
    JsonObject j = outs.add<JsonObject>();
    const bool all = !compact;
    if (all) {
      const char id[2] = {kOutputIds[n], 0};
      j["id"] = (const char *)id;
    }
    if (all || o.mode != d.mode) j["mode"] = kModeWords[(int)o.mode];
    if (all || o.division != d.division) {
      AsciiLabel(kDivisions[o.division].label, label, sizeof label);
      j["division"] = (const char *)label;
    }
    if (all || o.phase != d.phase) j["phase"] = o.phase;
    if (all || o.width != d.width) j["width"] = o.width;
    if (all || o.pulse_ms != d.pulse_ms) j["pulse_ms"] = o.pulse_ms;
    if (all || o.level != d.level) j["level"] = o.level;
    if (all || o.offset != d.offset) j["offset"] = o.offset;
    if (all || o.range != d.range) j["range"] = kRangeWords[(int)o.range];
    if (all || o.trig_source != d.trig_source) j["trig_source"] = kTrigSourceWords[o.trig_source];
    if (all || o.trig_length != d.trig_length) j["trig_length"] = kTrigLengths[o.trig_length].label;
    if (all || o.mute != d.mute) j["mute"] = o.mute;
    if (all || o.probability != d.probability) j["probability"] = o.probability;
    if (all || o.steps != d.steps) j["steps"] = o.steps;
    if (all || o.hits != d.hits) j["hits"] = o.hits;
    if (all || o.rests != d.rests) j["rests"] = o.rests;
    if (all || o.ghosts != d.ghosts) j["ghosts"] = o.ghosts;
    if (all || o.rotate != d.rotate) j["rotate"] = o.rotate;
    if (all || o.pattern != d.pattern) {
      char pat[33];
      for (int i = 0; i < 32; ++i) pat[i] = o.pattern >> i & 1u ? 'x' : '.';
      pat[32] = 0;
      j["pattern"] = pat;
    }
    if (all || o.shape != d.shape) j["shape"] = kShapeWords[(int)o.shape];
    if (all || o.invert != d.invert) j["invert"] = o.invert;
    if (all || o.smooth != d.smooth) j["smooth"] = o.smooth;
    if (all || o.ratchet != d.ratchet) j["ratchet"] = o.ratchet;
    if (all || o.spacing != d.spacing) j["spacing"] = o.spacing;
    if (all || o.humanise != d.humanise) j["humanise"] = o.humanise;
    if (all || o.cohesion != d.cohesion) j["cohesion"] = o.cohesion;  // 0 % = as before Cohesion
    if (all || o.swing != d.swing) {
      if (o.swing == kOutSwingGlobal) j["swing"] = "global";
      else if (o.swing <= kOutSwingOff) j["swing"] = "off";
      else if (o.swing == kSwingTriplet) j["swing"] = 66.7;
      else j["swing"] = o.swing;
    }
    if (all || o.scale != d.scale) j["scale"] = o.scale;
    if (all || o.root != d.root) j["root"] = o.root;
    // Modulation: only the connections in use; Amount 100 %, Offset 0, Slew 0 and the
    // usual Hold (Step for rhythm settings, else Track) are left out.
    if (RoutesInUse(o)) {
      JsonArray mods = j["mod"].to<JsonArray>();
      for (const Route &r : o.mod) {
        if (r.source == ModSource::kOff) continue;
        if (compact) {
          JsonArray a = mods.add<JsonArray>();
          a.add(kModSourceWords[(int)r.source]);
          if (r.kind == TargetKind::kTrigger) {
            a.add(NameOf((TriggerAction)r.target));
            continue;
          }
          const OutputParam p = (OutputParam)r.target;
          a.add(RangeOf(p).name);
          const HoldMode dh = RhythmTarget(p) ? HoldMode::kStep : HoldMode::kTrack;
          int last = r.slew_ms ? 4 : r.hold != dh ? 3 : r.offset ? 2 : r.amount != 100 ? 1 : 0;
          if (last < 1 && p == OutputParam::kRatchet) last = 1;
          if (last >= 1) a.add(r.amount);
          if (last >= 2) a.add(r.offset);
          if (last >= 3) a.add(kHoldWords[(int)r.hold]);
          if (last >= 4) a.add(r.slew_ms);
          continue;
        }
        JsonObject m = mods.add<JsonObject>();
        m["source"] = kModSourceWords[(int)r.source];
        if (r.kind == TargetKind::kTrigger) {
          m["action"] = NameOf((TriggerAction)r.target);
          continue;
        }
        const OutputParam p = (OutputParam)r.target;
        m["target"] = RangeOf(p).name;
        if (r.amount != 100) m["amount"] = r.amount;
        if (r.offset != 0) m["offset"] = r.offset;
        if (r.hold != (RhythmTarget(p) ? HoldMode::kStep : HoldMode::kTrack)) m["hold"] = kHoldWords[(int)r.hold];
        if (r.slew_ms) m["slew_ms"] = r.slew_ms;
      }
    }
  }

  // System › Modulation: the connections in use, in their order.
  {
    bool any = false;
    for (const Route &r : s.global) any |= r.source != ModSource::kOff;
    if (any) {
      JsonArray gl = doc["modulation"].to<JsonArray>();
      for (int i = 0; i < kMaxGlobalRoutes; ++i) {
        const Route &r = s.global[i];
        if (r.source == ModSource::kOff) continue;
        JsonObject m = gl.add<JsonObject>();
        m["row"] = i + 1;
        m["source"] = kModSourceWords[(int)r.source];
        m["target"] = RangeOf((GlobalParam)r.target).name;
        if (r.amount != 100) m["amount"] = r.amount;
        if (r.offset != 0) m["offset"] = r.offset;
        if (r.hold != HoldMode::kTrack) m["hold"] = kHoldWords[(int)r.hold];
        if (r.slew_ms) m["slew_ms"] = r.slew_ms;
      }
    }
  }

  // System › Modulators. In the list in flash only when not as from the factory.
  const IntModConfig *fm = fd.intmod;
  if (!compact || memcmp(fm, s.intmod, sizeof s.intmod) != 0) {
    JsonArray mods = doc["modulators"].to<JsonArray>();
    for (int i = 0; i < kNumIntMods; ++i) {
      const IntModConfig &m = s.intmod[i];
      JsonObject j = mods.add<JsonObject>();
      j["type"] = NameOf(m.type);
      j["rate"] = kIntModRates[m.rate % kNumIntModRates].label;
      j["phase"] = m.phase;
      j["seed"] = m.seed;
    }
  }
}

size_t PresetToJson(const char *name, const Settings &s, char *buf, size_t size) {
  JsonDocument doc;
  FillPreset(doc.to<JsonObject>(), name, s);
  const size_t len = measureJsonPretty(doc);
  if (doc.overflowed() || len + 2 > size) return 0;
  serializeJsonPretty(doc, buf, size);
  buf[len] = '\n';
  buf[len + 1] = 0;
  return len + 1;
}

size_t PresetToJsonLine(const char *name, const Settings &s, char *buf, size_t size) {
  JsonDocument doc;
  FillPreset(doc.to<JsonObject>(), name, s);
  const size_t len = measureJson(doc);
  if (doc.overflowed() || len + 1 > size) return 0;
  serializeJson(doc, buf, size);
  return len;
}

static bool ParsePreset(JsonObjectConst root, char *name, Settings &s, Reader &r);

bool PresetFromJson(const char *text, size_t len, char *name, Settings &s, char *err, size_t err_size) {
  Reader r(err, err_size);
  if (len > kPresetJsonInputMax) {
    r.Fail("", "file too long");
    return false;
  }
  JsonDocument doc;
  const DeserializationError e = deserializeJson(doc, text, len);
  if (e) {
    r.Fail("", "not valid JSON (%s)", e.c_str());
    return false;
  }
  if (!doc.is<JsonObjectConst>()) {
    r.Fail("", "not a isochron preset");
    return false;
  }
  return ParsePreset(doc.as<JsonObjectConst>(), name, s, r);
}

static bool SameRoute(const Route &a, const Route &b) {
  return a.source == b.source && a.kind == b.kind && a.target == b.target && a.amount == b.amount &&
         a.offset == b.offset && a.hold == b.hold && a.slew_ms == b.slew_ms;
}

// The preset part of 'a' and 'b' is the same; otherwise 'r' names the first place that differs.
static bool SamePresetPart(const Settings &a, const Settings &b, Reader &r) {
  const ClockSettings &x = a.clock, &y = b.clock;
  if (x.bpm != y.bpm || x.source != y.source || x.ppqn_index != y.ppqn_index || x.ratio_index != y.ratio_index ||
      x.ext_start != y.ext_start || x.beats_per_bar != y.beats_per_bar || x.swing != y.swing ||
      x.swing_grid != y.swing_grid || x.reset != y.reset) {
    r.Fail("clock", "values do not fit together");
    return false;
  }
  char p[32];
  for (int n = 0; n < kNumOutputs; ++n) {
    for (int i = 0; i < kMaxRoutesPerOutput; ++i)
      if (!SameRoute(a.out[n].mod[i], b.out[n].mod[i])) {
        snprintf(p, sizeof p, "outputs[%d].mod[%d]", n, i);
        r.Fail(p, "this connection is not possible here");
        return false;
      }
    if (a.out[n] != b.out[n]) {
      snprintf(p, sizeof p, "outputs[%d]", n);
      r.Fail(p, "values do not fit together (e.g. Hits more than Steps)");
      return false;
    }
  }
  for (int i = 0; i < kMaxGlobalRoutes; ++i)
    if (!SameRoute(a.global[i], b.global[i])) {
      snprintf(p, sizeof p, "modulation (row %d)", i + 1);
      r.Fail(p, "this connection is not possible here");
      return false;
    }
  bool roles = a.start_mode == b.start_mode && a.rotate_first == b.rotate_first && a.rotate_last == b.rotate_last;
  for (int n = 0; n < kNumTrigIn; ++n) roles = roles && a.tr_role[n] == b.tr_role[n];
  for (int n = 0; n < kNumCvIn; ++n) roles = roles && a.cv_role[n] == b.cv_role[n];
  if (!roles) {
    r.Fail("inputs", "values do not fit together");
    return false;
  }
  for (int i = 0; i < kNumIntMods; ++i) {
    const IntModConfig &m = a.intmod[i], &k = b.intmod[i];
    if (m.type != k.type || m.rate != k.rate || m.phase != k.phase || m.seed != k.seed) {
      snprintf(p, sizeof p, "modulators[%d]", i);
      r.Fail(p, "values do not fit together");
      return false;
    }
  }
  return true;
}

// Reads one preset object; on failure 'r' holds the error and nothing changes.
static bool ParsePreset(JsonObjectConst root, char *name, Settings &s, Reader &r) {
  static const char *const kRootKeys[] = {"format", "version", "name", "clock", "inputs", "outputs", "modulators", "modulation"};
  JsonVariantConst fmt = root["format"];
  if (!fmt.is<const char *>() ||
      (strcmp(fmt.as<const char *>(), kFormat) != 0)) {
    r.Fail("format", "\"%s\" is needed", kFormat);
    return false;
  }
  JsonVariantConst ver = root["version"];
  if (!ver.is<long>() || ver.is<bool>() || ver.as<long>() < 1) {
    r.Fail("version", "a whole number from 1 is needed");
    return false;
  }
  if (ver.as<long>() > kPresetJsonVersion && !r.lenient) {
    r.Fail("version", "%ld needs a newer isochron", ver.as<long>());
    return false;
  }
  r.OnlyKeys(root, "", kRootKeys, 8);

  // Name: 1–12 characters that the name editor can show.
  char new_name[kPresetNameLen + 1] = {};
  JsonVariantConst nm = root["name"];
  if (!nm.is<const char *>()) {
    r.Fail("name", "text in quotes is needed");
  } else {
    const char *t = nm.as<const char *>();
    const size_t n = strlen(t);
    if (n == 0 || n > (size_t)kPresetNameLen) r.Fail("name", "1 to %d characters", kPresetNameLen);
    for (size_t i = 0; i < n && r.ok(); ++i)
      if (!memchr(kNameChars, t[i], kNumNameChars)) r.Fail("name", "character '%c' cannot be shown", t[i]);
    if (r.ok()) memcpy(new_name, t, n);
  }

  Settings t;
  DefaultSettings(t);
  PresetFormatDefaults(t);
  t.setup = s.setup;

  JsonVariantConst cv = root["clock"];
  if (!cv.isNull() && !cv.is<JsonObjectConst>()) r.Fail("clock", "{ … } is needed");
  if (cv.is<JsonObjectConst>()) {
    JsonObjectConst c = cv.as<JsonObjectConst>();
    static const char *const kKeys[] = {"bpm", "source", "ext_ppqn", "ext_ratio", "ext_start", "bar", "swing", "swing_grid", "reset"};
    r.OnlyKeys(c, "clock", kKeys, 9);
    ClockSettings &k = t.clock;
    r.Int(c, "clock", "bpm", kMinBpm, kMaxBpm, k.bpm);
    r.Word(c, "clock", "source", kSourceWords, 2, k.source);
    JsonVariantConst pq = c["ext_ppqn"];
    if (!pq.isNull() && r.ok()) {
      int i = 0;
      while (i < kNumPpqnValues && !(pq.is<long>() && !pq.is<bool>() && pq.as<long>() == kExtPpqnValues[i])) ++i;
      if (i == kNumPpqnValues) r.Fail("clock.ext_ppqn", "1, 2, 4, 8 or 24");
      else k.ppqn_index = (uint8_t)i;
    }
    JsonVariantConst ra = c["ext_ratio"];
    if (!ra.isNull() && r.ok()) {
      if (!ra.is<const char *>()) r.Fail("clock.ext_ratio", "text in quotes is needed");
      int i = 0;
      while (r.ok() && i < kNumExtRatios && !SameLabel(ra.as<const char *>(), kExtRatios[i].label)) ++i;
      if (i == kNumExtRatios) r.Fail("clock.ext_ratio", "\"/4\" to \"x4\"");
      else if (r.ok()) k.ratio_index = (uint8_t)i;
    }
    r.Word(c, "clock", "ext_start", kExtStartWords, 2, k.ext_start);
    r.Int(c, "clock", "bar", kMinBeatsPerBar, kMaxBeatsPerBar, k.beats_per_bar);
    r.SwingNumber(c, "clock", "swing", kMinSwing, k.swing);
    static const char *const kGridWords[kNumSwingGrids] = {"1/4", "1/8", "1/16", "1/32", "1/64"};
    r.Word(c, "clock", "swing_grid", kGridWords, kNumSwingGrids, k.swing_grid);
    r.Word(c, "clock", "reset", kResetWords, 3, k.reset);
  }

  JsonVariantConst iv = root["inputs"];
  if (!iv.isNull() && !iv.is<JsonObjectConst>()) r.Fail("inputs", "{ … } is needed");
  if (iv.is<JsonObjectConst>()) {
    JsonObjectConst in = iv.as<JsonObjectConst>();
    static const char *const kKeys[] = {"tr", "cv", "start_mode", "rotate_first", "rotate_last"};
    r.OnlyKeys(in, "inputs", kKeys, 5);
    JsonVariantConst tv = in["tr"];
    if (!tv.isNull()) {
      if (!tv.is<JsonArrayConst>() || tv.size() != (size_t)kNumTrigIn) {
        r.Fail("inputs.tr", "a list of %d roles is needed", kNumTrigIn);
      } else {
        int clocks = 0;
        for (int n = 0; n < kNumTrigIn; ++n) {
          char p[24];
          snprintf(p, sizeof p, "inputs.tr[%d]", n);
          int role = (int)t.tr_role[n];
          r.Word(tv[n], p, kRoleWords, (int)(sizeof kRoleWords / sizeof kRoleWords[0]), role, RoleAllowed);
          t.tr_role[n] = (InputRole)role;
          clocks += t.tr_role[n] == InputRole::kClock;
        }
        if (clocks > 1) r.Fail("inputs.tr", "only one input can be Clock");
      }
    }
    JsonVariantConst cvv = in["cv"];
    if (!cvv.isNull()) {
      if (!cvv.is<JsonArrayConst>() || cvv.size() != (size_t)kNumCvIn) {
        r.Fail("inputs.cv", "a list of %d roles is needed", kNumCvIn);
      } else {
        for (int n = 0; n < kNumCvIn; ++n) {
          char p[24];
          snprintf(p, sizeof p, "inputs.cv[%d]", n);
          r.Word(cvv[n], p, kCvRoleWords, 9, t.cv_role[n], CvRoleAllowed);
        }
      }
    }
    r.Word(in, "inputs", "start_mode", kStartModeWords, 2, t.start_mode);
    static const char *const kIds[] = {"A", "B", "C", "D"};
    r.Word(in, "inputs", "rotate_first", kIds, kNumOutputs, t.rotate_first);
    r.Word(in, "inputs", "rotate_last", kIds, kNumOutputs, t.rotate_last);
  }

  JsonVariantConst ov = root["outputs"];
  if (!ov.isNull()) {
    if (!ov.is<JsonArrayConst>() || ov.size() != (size_t)kNumOutputs) {
      r.Fail("outputs", "a list of %d outputs is needed", kNumOutputs);
    } else {
      for (int n = 0; n < kNumOutputs && r.ok(); ++n) {
        char p[24];
        snprintf(p, sizeof p, "outputs[%d]", n);
        if (!ov[n].is<JsonObjectConst>()) {
          r.Fail(p, "{ … } is needed");
          break;
        }
        JsonObjectConst j = ov[n].as<JsonObjectConst>();
        static const char *const kKeys[] = {"id", "mode", "division", "phase", "width", "pulse_ms", "level",
                                            "offset", "range", "trig_source", "trig_length", "mute",
                                            "probability", "steps", "hits", "rests", "ghosts", "rotate", "pattern",
                                            "shape", "invert", "smooth", "ratchet", "spacing", "humanise", "cohesion", "swing",
                                            "scale", "root", "mod"};
        r.OnlyKeys(j, p, kKeys, sizeof kKeys / sizeof kKeys[0]);
        OutputConfig &o = t.out[n];
        char q[40];
        JsonVariantConst id = j["id"];
        if (!id.isNull() && r.ok()) {
          const char want[2] = {kOutputIds[n], 0};
          Reader::Path(q, sizeof q, p, "id");
          if (!id.is<const char *>() || !Same(id.as<const char *>(), want)) r.Fail(q, "\"%s\" is needed here", want);
        }
        r.Word(j, p, "mode", kModeWords, (int)(sizeof kModeWords / sizeof kModeWords[0]), o.mode, ModeAllowed);
        JsonVariantConst dv = j["division"];
        if (!dv.isNull() && r.ok()) {
          Reader::Path(q, sizeof q, p, "division");
          if (!dv.is<const char *>()) {
            r.Fail(q, "text in quotes is needed");
          } else {
            int i = 0;
            while (i < kNumDivisionSteps && !SameLabel(dv.as<const char *>(), kDivisions[i].label)) ++i;
            if (i == kNumDivisionSteps) r.Fail(q, "unknown division \"%.12s\"", dv.as<const char *>());
            else o.division = (uint8_t)i;
          }
        }
        r.Int(j, p, "phase", 0, 99, o.phase);
        r.Int(j, p, "width", 0, 100, o.width);
        r.Int(j, p, "pulse_ms", 1, 100, o.pulse_ms);
        r.Int(j, p, "level", 0, 100, o.level);
        r.Int(j, p, "offset", 0, 100, o.offset);
        r.Word(j, p, "range", kRangeWords, kNumRanges, o.range);
        r.Word(j, p, "trig_source", kTrigSourceWords, kNumTrigSources, o.trig_source);
        JsonVariantConst lv = j["trig_length"];
        if (!lv.isNull() && r.ok()) {
          Reader::Path(q, sizeof q, p, "trig_length");
          int i = 0;
          while (lv.is<const char *>() && i < kNumTrigLengths && !Same(lv.as<const char *>(), kTrigLengths[i].label)) ++i;
          if (!lv.is<const char *>() || i == kNumTrigLengths) r.Fail(q, "\"1/16\", \"1/8\", \"1/4\", \"1/2\", \"1\", \"2\", \"4\" or \"8\"");
          else o.trig_length = (uint8_t)i;
        }
        r.Int(j, p, "probability", 0, 100, o.probability);
        r.Int(j, p, "steps", 1, kMaxEuclidSteps, o.steps);
        r.Int(j, p, "hits", 0, o.steps, o.hits);
        r.Int(j, p, "rests", 0, MaxEuclidRests(o.steps), o.rests);
        {
          const int free_steps = o.steps - o.hits;
          r.Int(j, p, "ghosts", 0, free_steps, o.ghosts);
        }
        r.Int(j, p, "rotate", 0, o.steps + o.rests - 1, o.rotate);
        r.Pattern(j, p, "pattern", o.pattern);
        JsonVariantConst mv = j["mute"];
        if (!mv.isNull() && r.ok()) {
          Reader::Path(q, sizeof q, p, "mute");
          if (!mv.is<bool>()) r.Fail(q, "true or false");
          else o.mute = mv.as<bool>();
        }
        r.Word(j, p, "shape", kShapeWords, kWaveShapeValues, o.shape);
        o.shape = ValidShape((int)o.shape);
        r.Int(j, p, "smooth", 0, 100, o.smooth);
        r.Int(j, p, "ratchet", 1, kMaxRatchet, o.ratchet);
        r.Int(j, p, "spacing", kMinSpacing, kMaxSpacing, o.spacing);
        r.Int(j, p, "humanise", 0, 100, o.humanise);
        r.Int(j, p, "cohesion", 0, 100, o.cohesion);
        r.Swing(j, p, "swing", o.swing);
        r.Int(j, p, "scale", 0, kNumScaleChoices - 1, o.scale);
        r.Int(j, p, "root", 0, 11, o.root);
        JsonVariantConst iv = j["invert"];
        if (!iv.isNull() && r.ok()) {
          Reader::Path(q, sizeof q, p, "invert");
          if (!iv.is<bool>()) r.Fail(q, "true or false");
          else o.invert = iv.as<bool>();
        }
        JsonVariantConst mv2 = j["mod"];
        if (!mv2.isNull() && r.ok()) {
          Reader::Path(q, sizeof q, p, "mod");
          if (!mv2.is<JsonArrayConst>() || mv2.size() > (size_t)kMaxRoutesPerOutput) {
            r.Fail(q, "a list of up to %d connections is needed", kMaxRoutesPerOutput);
          } else {
            for (int i = 0; i < (int)mv2.size() && r.ok(); ++i) {
              char mp[40];
              snprintf(mp, sizeof mp, "%s.mod[%d]", p, i);
              JsonDocument conv;
              JsonObjectConst m;
              if (mv2[i].is<JsonArrayConst>()) {
                JsonArrayConst a = mv2[i].as<JsonArrayConst>();
                JsonObject o2 = conv.to<JsonObject>();
                if (a.size() < 2 || a.size() > 6 || !a[1].is<const char *>()) {
                  r.Fail(mp, "[source, setting, …] is needed");
                  break;
                }
                o2["source"] = a[0];
                bool action = false;
                for (int k = 0; k < (int)TriggerAction::kCount && a.size() == 2; ++k)
                  action |= Same(a[1].as<const char *>(), NameOf((TriggerAction)k));
                o2[action ? "action" : "target"] = a[1];
                static const char *const kPos[] = {"amount", "offset", "hold", "slew_ms"};
                for (int k = 2; k < (int)a.size(); ++k) o2[kPos[k - 2]] = a[k];
                m = conv.as<JsonObjectConst>();
              } else if (mv2[i].is<JsonObjectConst>()) {
                m = mv2[i].as<JsonObjectConst>();
              } else {
                r.Fail(mp, "{ … } is needed");
                break;
              }
              static const char *const kModKeys[] = {"source", "target", "action", "amount", "offset", "hold", "slew_ms"};
              r.OnlyKeys(m, mp, kModKeys, 7);
              Route rt;
              char mq[48];
              Reader::Path(mq, sizeof mq, mp, "source");
              if (m["source"].isNull()) r.Fail(mq, "a source is needed");
              r.Word(m, mp, "source", kModSourceWords, kNumModSourcesOffered, rt.source);
              if (r.ok() && rt.source == ModSource::kOff) r.Fail(mq, "CV1–CV4, TR1–TR4, OutA–OutD or Int1–Int4");
              const bool has_t = !m["target"].isNull(), has_a = !m["action"].isNull();
              if (r.ok() && has_t == has_a) r.Fail(mp, "either \"target\" or \"action\" is needed");
              if (r.ok() && has_a) {
                static const char *const kActs[] = {"Reset", "Mute", "Hold", "Retrigger", "Sample", "Fill", "Ratchet"};
                rt.kind = TargetKind::kTrigger;
                r.Word(m, mp, "action", kActs, (int)TriggerAction::kCount, rt.target);
                Reader::Path(mq, sizeof mq, mp, "action");
                for (const char *k : {"amount", "offset", "hold", "slew_ms"})
                  if (r.ok() && !m[k].isNull()) r.Fail(mq, "a trigger action has no \"%s\"", k);
              } else if (r.ok()) {
                rt.kind = TargetKind::kParam;
                JsonVariantConst tv2 = m["target"];
                Reader::Path(mq, sizeof mq, mp, "target");
                int t = 0;
                while (tv2.is<const char *>() && t < (int)OutputParam::kCount &&
                       !(TargetAvailable((OutputParam)t) && SameLabel(tv2.as<const char *>(), RangeOf((OutputParam)t).name)))
                  ++t;
                if (!tv2.is<const char *>() || t == (int)OutputParam::kCount) {
                  r.Fail(mq, "unknown setting");
                } else {
                  rt.target = (uint8_t)t;
                  rt.hold = RhythmTarget((OutputParam)t) ? HoldMode::kStep : HoldMode::kTrack;
                  r.Int(m, mp, "amount", -100, 100, rt.amount);
                  r.Int(m, mp, "offset", -100, 100, rt.offset);
                  r.Word(m, mp, "hold", kHoldWords, 3, rt.hold);
                  r.Int(m, mp, "slew_ms", 0, kMaxSlewMs, rt.slew_ms);
                }
              }
              if (r.ok() && FindRoute(o, rt.kind, rt.target) >= 0)
                r.Fail(mp, "only one connection per setting or action");
              if (r.ok()) o.mod[i] = rt;
            }
          }
        }
      }
    }
  }

  // System › Modulation: missing = no connections.
  JsonVariantConst gv = root["modulation"];
  if (!gv.isNull() && r.ok()) {
    if (!gv.is<JsonArrayConst>() || gv.size() > (size_t)kMaxGlobalRoutes) {
      r.Fail("modulation", "a list of up to %d connections is needed", kMaxGlobalRoutes);
    } else {
      for (int i = 0; i < (int)gv.size() && r.ok(); ++i) {
        char mp[24];
        snprintf(mp, sizeof mp, "modulation[%d]", i);
        if (!gv[i].is<JsonObjectConst>()) {
          r.Fail(mp, "{ … } is needed");
          break;
        }
        JsonObjectConst m = gv[i].as<JsonObjectConst>();
        static const char *const kKeys[] = {"row", "source", "target", "amount", "offset", "hold", "slew_ms"};
        r.OnlyKeys(m, mp, kKeys, 7);
        int row = i + 1;
        r.Int(m, mp, "row", 1, kMaxGlobalRoutes, row);
        Route rt;
        char mq[40];
        Reader::Path(mq, sizeof mq, mp, "source");
        if (m["source"].isNull()) r.Fail(mq, "a source is needed");
        r.Word(m, mp, "source", kModSourceWords, kNumModSourcesOffered, rt.source);
        if (r.ok() && rt.source == ModSource::kOff) r.Fail(mq, "CV1–CV4, TR1–TR4, OutA–OutD or Int1–Int4");
        Reader::Path(mq, sizeof mq, mp, "target");
        const char *tw = m["target"].is<const char *>() ? m["target"].as<const char *>() : nullptr;
        int target = -1;
        for (int k = 0; tw && k < kNumGlobalTargets; ++k)
          if (Same(tw, RangeOf(kGlobalTargets[k]).name)) target = (int)kGlobalTargets[k];
        if (r.ok() && target < 0) r.Fail(mq, "BPM, Multiplier, Swing, Density, Rotate First or Rotate Last");
        if (!r.ok()) break;
        rt.kind = TargetKind::kParam;
        rt.target = (uint8_t)target;
        r.Int(m, mp, "amount", -100, 100, rt.amount);
        r.Int(m, mp, "offset", -100, 100, rt.offset);
        r.Word(m, mp, "hold", kHoldWords, 3, rt.hold);
        r.Int(m, mp, "slew_ms", 0, kMaxSlewMs, rt.slew_ms);
        if (r.ok() && t.global[row - 1].source != ModSource::kOff) r.Fail(mp, "row %d twice", row);
        if (r.ok()) t.global[row - 1] = rt;
      }
    }
  }

  // System › Modulators: missing = as from the factory.
  JsonVariantConst mv = root["modulators"];
  if (!mv.isNull() && r.ok()) {
    if (!mv.is<JsonArrayConst>() || mv.size() != (size_t)kNumIntMods) {
      r.Fail("modulators", "a list of %d modulators is needed", kNumIntMods);
    } else {
      static const char *kTypes[(int)IntModType::kCount];
      static const char *kRates[kNumIntModRates];
      for (int k = 0; k < (int)IntModType::kCount; ++k) kTypes[k] = NameOf((IntModType)k);
      for (int k = 0; k < kNumIntModRates; ++k) kRates[k] = kIntModRates[k].label;
      for (int i = 0; i < kNumIntMods && r.ok(); ++i) {
        char p[24];
        snprintf(p, sizeof p, "modulators[%d]", i);
        if (!mv[i].is<JsonObjectConst>()) {
          r.Fail(p, "{ … } is needed");
          break;
        }
        JsonObjectConst m = mv[i].as<JsonObjectConst>();
        static const char *const kKeys[] = {"type", "rate", "phase", "seed"};
        r.OnlyKeys(m, p, kKeys, 4);
        IntModConfig &c = t.intmod[i];
        r.Word(m, p, "type", kTypes, (int)IntModType::kCount, c.type);
        r.Word(m, p, "rate", kRates, kNumIntModRates, c.rate);
        r.Int(m, p, "phase", 0, 100, c.phase);
        r.Int(m, p, "seed", 0, 255, c.seed);
      }
    }
  }

  if (!r.ok()) return false;
  // What the checks above let through must not be changed silently
  // afterwards. Sanitise is the last guard; if it changes anything, the file is refused
  // with the place named (e.g. a trigger action from a source that cannot give one, Hits
  // more than Steps).
  const Settings before = t;
  Sanitise(t);
  if (!r.lenient && !SamePresetPart(before, t, r)) return false;
  memcpy(name, new_name, sizeof new_name);
  s.clock = t.clock;
  for (int n = 0; n < kNumOutputs; ++n) s.out[n] = t.out[n];
  for (int n = 0; n < kNumTrigIn; ++n) s.tr_role[n] = t.tr_role[n];
  for (int n = 0; n < kNumCvIn; ++n) s.cv_role[n] = t.cv_role[n];
  s.start_mode = t.start_mode;
  s.rotate_first = t.rotate_first;
  s.rotate_last = t.rotate_last;
  memcpy(s.intmod, t.intmod, sizeof s.intmod);
  for (int i = 0; i < kMaxGlobalRoutes; ++i) s.global[i] = t.global[i];
  return true;
}

// ---- all presets in one file (flash): {"format": "isochron-preset-list", "version": 1,
//      "presets": [{"slot": 1, "preset": {…}}, {"slot": 5, "deleted": true, "preset": {…}}]}

static const char kListFormat[] = "isochron-preset-list";

size_t PresetListToJson(const PresetRecord *user, int count, char *buf, size_t size, const PresetListKeep *keep) {
  JsonDocument doc;
  doc["format"] = kListFormat;
  doc["version"] = kPresetJsonVersion;
  JsonArray list = doc["presets"].to<JsonArray>();
  for (int i = 0; i < count; ++i) {
    const PresetRecord &rec = user[i];
    if (rec.used != 1 && rec.used != 2) {
      if (keep && i < 32 && (keep->bad >> i & 1u) && keep->len[i])
        list.add(serialized(keep->text + keep->at[i], keep->len[i]));
      continue;
    }
    JsonObject e = list.add<JsonObject>();
    e["slot"] = i + 1;
    if (rec.used == 2) e["deleted"] = true;
    char name[kPresetNameLen + 1];
    memcpy(name, rec.name, sizeof name);
    name[kPresetNameLen] = 0;
    FillPreset(e["preset"].to<JsonObject>(), name, rec.s, true);
  }
  const size_t len = measureJson(doc);
  if (doc.overflowed() || len + 1 > size) return 0;
  serializeJson(doc, buf, size);
  return len;
}

bool PresetListFromJson(const char *text, size_t len, PresetRecord *user, int count, char *err, size_t err_size,
                        PresetListKeep *keep) {
  Reader r(err, err_size);
  if (keep) {
    keep->bad = 0;
    keep->used = 0;
    keep->no_memory = false;
    for (int i = 0; i < 32; ++i) keep->at[i] = keep->len[i] = 0;
  }
  JsonDocument doc;
  const DeserializationError e = deserializeJson(doc, text, len);
  if (e) {
    if (keep && e == DeserializationError::NoMemory) keep->no_memory = true;
    r.Fail("", "not valid JSON (%s)", e.c_str());
    return false;
  }
  JsonObjectConst root = doc.as<JsonObjectConst>();
  JsonVariantConst fmt = root["format"];
  if (!fmt.is<const char *>() ||
      (strcmp(fmt.as<const char *>(), kListFormat) != 0)) {
    r.Fail("format", "\"%s\" is needed", kListFormat);
    return false;
  }
  JsonVariantConst ver = root["version"];
  if (!ver.is<long>() || ver.as<long>() < 1 || (ver.as<long>() > kPresetJsonVersion && !keep)) {
    r.Fail("version", "not readable by this isochron");
    return false;
  }
  JsonArrayConst list = root["presets"].as<JsonArrayConst>();
  if (list.isNull()) {
    r.Fail("presets", "a list is needed");
    return false;
  }
  for (int i = 0; i < count; ++i) user[i].used = 0;
  int n = 0;
  for (JsonVariantConst v : list) {
    char p[24];
    snprintf(p, sizeof p, "presets[%d]", n++);
    JsonObjectConst o = v.as<JsonObjectConst>();
    const long slot = o["slot"] | 0L;
    if (o.isNull() || slot < 1 || slot > count) {
      if (!keep) {
        r.Fail(p, "slot 1 to %d is needed", count);
        return false;
      }
      continue;
    }
    PresetRecord &rec = user[slot - 1];
    if (!keep) {
      memset(rec.name, 0, sizeof rec.name);
      DefaultSettings(rec.s);
      if (!ParsePreset(o["preset"].as<JsonObjectConst>(), rec.name, rec.s, r)) return false;
      rec.used = (o["deleted"] | false) ? 2 : 1;
      continue;
    }
    // One preset that cannot be read does not cost the others. It is left
    // empty and its text kept, to be written back unchanged.
    char e1[64];
    Reader one(e1, sizeof e1);
    one.lenient = true;
    PresetRecord t = rec;
    memset(t.name, 0, sizeof t.name);
    DefaultSettings(t.s);
    if (ParsePreset(o["preset"].as<JsonObjectConst>(), t.name, t.s, one)) {
      t.used = (o["deleted"] | false) ? 2 : 1;
      rec = t;
      keep->bad &= ~(1u << (slot - 1));
      continue;
    }
    rec.used = 0;
    keep->bad |= 1u << (slot - 1);
    if (!*keep->why) snprintf(keep->why, sizeof keep->why, "%02d %.60s", (int)slot, e1);
    const size_t need = measureJson(v);
    if (keep->text && keep->used + need + 1 <= keep->size) {
      serializeJson(v, keep->text + keep->used, keep->size - keep->used);
      keep->at[slot - 1] = (uint32_t)keep->used;
      keep->len[slot - 1] = (uint32_t)need;
      keep->used += need;
    } else {
      keep->len[slot - 1] = 0;
    }
  }
  return true;
}

bool UniqueUserName(const char *name, int slot, const char *(*used)(int s, void *ctx), void *ctx, char *out,
                    size_t size) {
  auto taken = [&](const char *n) {
    for (int s = 1; s <= kUserPresetSlots; ++s) {
      if (s == slot) continue;
      const char *u = used(s, ctx);
      if (u && strcmp(u, n) == 0) return true;
    }
    return false;
  };
  snprintf(out, size, "%s", name);
  if (!taken(out)) return true;
  int stem = (int)strlen(name);
  while (stem > 0 && name[stem - 1] >= '0' && name[stem - 1] <= '9') --stem;
  if (stem == 0) stem = (int)strlen(name);
  for (int k = 2; k <= 99; ++k) {
    char num[4];
    snprintf(num, sizeof num, "%d", k);
    int keep = stem;
    const int room = kPresetNameLen - (int)strlen(num);
    if (keep > room) {
      keep = room;
      while (keep > 0 && name[keep - 1] == ' ') --keep;
    }
    snprintf(out, size, "%.*s%s", keep, name, num);
    if (!taken(out)) return true;
  }
  return false;
}

bool PresetListImport(const char *text, size_t len, PresetRecord *user, int count, PresetImport &res, char *err,
                      size_t err_size, const PresetRecord *old) {
  Reader r(err, err_size);
  res = PresetImport();
  JsonDocument doc;
  const DeserializationError e = deserializeJson(doc, text, len);
  if (e) {
    r.Fail("", "not valid JSON (%s)", e.c_str());
    return false;
  }
  JsonObjectConst root = doc.as<JsonObjectConst>();
  JsonVariantConst fmt = root["format"];
  if (!fmt.is<const char *>() ||
      (strcmp(fmt.as<const char *>(), kListFormat) != 0)) {
    r.Fail("format", "\"%s\" is needed", kListFormat);
    return false;
  }
  JsonVariantConst ver = root["version"];
  if (!ver.is<long>() || ver.as<long>() < 1 || ver.as<long>() > kPresetJsonVersion) {
    r.Fail("version", "not readable by this isochron");
    return false;
  }
  JsonArrayConst list = root["presets"].as<JsonArrayConst>();
  if (list.isNull()) {
    r.Fail("presets", "a list is needed");
    return false;
  }
  for (int i = 0; i < count; ++i) {
    user[i].used = 0;
    memset(user[i].name, 0, sizeof user[i].name);
  }
  auto refuse = [&](int slot, const char *why, bool mask = true) {
    if (res.refused < 32) {
      res.refusal[res.refused].slot = slot;
      snprintf(res.refusal[res.refused].why, sizeof res.refusal[0].why, "%s", why);
    }
    ++res.refused;
    if (mask && slot >= 1 && slot <= count) res.refused_mask |= 1u << (slot - 1);
  };
  uint32_t seen = 0;
  for (JsonVariantConst v : list) {
    JsonObjectConst o = v.as<JsonObjectConst>();
    const long slot = o.isNull() ? 0L : (o["slot"] | 0L);
    if (slot < 1 || slot > count) {
      char why[40];
      snprintf(why, sizeof why, "slot 1 to %d is needed", count);
      refuse(0, why);
      continue;
    }
    if (seen & (1u << (slot - 1))) {
      refuse((int)slot, "slot twice in the list", false);
      continue;
    }
    seen |= 1u << (slot - 1);
    char e1[64];
    Reader one(e1, sizeof e1);
    PresetRecord &rec = user[slot - 1];
    PresetRecord t = rec;
    memset(t.name, 0, sizeof t.name);
    DefaultSettings(t.s);
    if (!ParsePreset(o["preset"].as<JsonObjectConst>(), t.name, t.s, one)) {
      refuse((int)slot, e1);
      continue;
    }
    t.used = (o["deleted"] | false) ? 2 : 1;
    rec = t;
  }
  uint32_t fixed = 0;
  if (old)
    for (int i = 0; i < count; ++i)
      if (res.refused_mask & (1u << i)) {
        user[i] = old[i];
        if (user[i].used == 1) fixed |= 1u << i;
      }
  struct Ctx { PresetRecord *u; int count; } c{user, count};
  auto used = [](int s, void *x) -> const char * {
    Ctx *c = (Ctx *)x;
    return s <= c->count && c->u[s - 1].used == 1 ? c->u[s - 1].name : nullptr;
  };
  for (int i = 0; i < count; ++i) {
    if (user[i].used != 1 || (fixed & (1u << i))) continue;
    bool clash = false;
    for (int j = 0; j < count && !clash; ++j)
      clash = j != i && (j < i || (fixed & (1u << j))) && user[j].used == 1 && strcmp(user[j].name, user[i].name) == 0;
    if (!clash) continue;
    char unique[kPresetNameLen + 1];
    if (!UniqueUserName(user[i].name, i + 1, used, &c, unique, sizeof unique)) {
      user[i] = old ? old[i] : PresetRecord();
      if (!old) user[i].used = 0;
      refuse(i + 1, "name already used");
      continue;
    }
    if (res.renamed < 32) {
      res.rename[res.renamed].slot = i + 1;
      snprintf(res.rename[res.renamed].name, sizeof res.rename[0].name, "%s", unique);
    }
    ++res.renamed;
    memset(user[i].name, 0, sizeof user[i].name);
    memcpy(user[i].name, unique, strlen(unique));
  }
  for (int i = 0; i < count; ++i) res.taken += user[i].used == 1 && !(res.refused_mask & (1u << i));
  return true;
}

}  // namespace tt
