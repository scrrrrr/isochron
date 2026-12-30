// isochron – the web editor link over USB Serial Copyright (C) 2026
// alh (alh@rawmedium.org) – GPLv3, see LICENSE
#include "engine/editor_link.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "engine/preset_json.h"
#include "engine/system_json.h"
#include "engine/presets.h"

namespace tt {

namespace {
TT_BIGMEM char line_[EditorLink::kMaxLine + 1];
TT_BIGMEM char reply_[kPresetListMax];
TT_BIGMEM PresetRecord restore_[kUserPresetSlots];

// "07" or "7" -> 7; 0 if it is not a number from 1 to 'max'.
int SlotArg(const char *s, int max, const char **rest) {
  char *end = nullptr;
  const long v = strtol(s, &end, 10);
  if (end == s || v < 1 || v > max) return 0;
  while (*end == ' ') ++end;
  *rest = end;
  return (int)v;
}

// Text for a JSON string: quotes and backslashes escaped, control characters left out.
const char *JsonText(const char *s, char *out, size_t size) {
  size_t k = 0;
  for (; *s && k + 3 < size; ++s) {
    if (*s == '"' || *s == '\\') out[k++] = '\\';
    if ((unsigned char)*s >= 32) out[k++] = *s;
  }
  out[k] = 0;
  return out;
}

constexpr size_t kLongLine = 1024;

bool Is(const char *l, const char *cmd) {
  const size_t n = strlen(cmd);
  return strncmp(l, cmd, n) == 0 && (l[n] == 0 || l[n] == ' ');
}
}  // namespace

void EditorLink::Begin(PresetStore *store, const char *firmware, Out out, void *ctx) {
  store_ = store;
  firmware_ = firmware;
  out_ = out;
  ctx_ = ctx;
  Reset();
}

void EditorLink::Reset() {
  n_ = 0;
  overflow_ = false;
  client_[0] = 0;
  last_[0] = 0;
  LogClear();
}

void EditorLink::Feed(char c) {
  if (c == '\r') return;
  if (c != '\n') {
    if (n_ < kMaxLine) line_[n_++] = c;
    else overflow_ = true;
    if (n_ == kLongLine && !overflow_ && connected()) {
      LogStart(Activity::kReceiving, "Receiving...");
      receiving_ = true;
    }
    return;
  }
  line_[n_] = 0;
  const size_t n = n_;
  n_ = 0;
  if (overflow_) {
    overflow_ = false;
    Error("line too long");
    return;
  }
  if (n) Line(line_, n);
}

void EditorLink::Reply(const char *head, const char *body, size_t body_len) {
  out_(head, strlen(head), ctx_);
  if (body) {
    out_(" ", 1, ctx_);
    out_(body, body_len, ctx_);
  }
  out_("\n", 1, ctx_);
}

void EditorLink::Error(const char *why) {
  char b[160];
  snprintf(b, sizeof b, "ERR %s", why);
  Reply(b);
  snprintf(last_, sizeof last_, "Error: %s", why);
  ++actions_;
  if (log_open_) {
    LogEnd(false, why);
  } else if (connected()) {
    char t[kLogLen];
    snprintf(t, sizeof t, "Error: %s.", why);
    LogAdd(t);
  }
}

void EditorLink::Done(const char *fmt, int slot) {
  snprintf(last_, sizeof last_, fmt, slot);
  ++actions_;
  if (log_open_) LogEnd(true);
}

const char *EditorLink::log_line(int i) const {
  const int first = log_n_ < kLogLines ? 0 : log_n_ - kLogLines;
  return log_[(first + i) % kLogLines];
}

void EditorLink::LogClear() {
  log_n_ = 0;
  log_open_ = receiving_ = read_last_ = false;
  ++log_rev_;
}

void EditorLink::LogStart(Activity what, const char *fmt, int a, int b) {
  if (!connected()) return;
  if (!receiving_) ++log_n_;
  receiving_ = false;
  read_last_ = false;
  snprintf(LogLast(), kLogLen, fmt, a, b);
  log_open_ = true;
  ++log_rev_;
  Tell(what);
}

void EditorLink::LogEnd(bool ok, const char *why) {
  if (!log_open_) return;
  log_open_ = false;
  char *l = LogLast();
  const size_t n = strlen(l);
  snprintf(l + n, kLogLen - n, ok ? " ok." : " failed.");
  if (!ok && why) {
    char t[kLogLen];
    snprintf(t, sizeof t, "%s.", why);
    if (t[0] >= 'a' && t[0] <= 'z') t[0] = (char)(t[0] - 'a' + 'A');
    LogAdd(t);
  }
  ++log_rev_;
}

void EditorLink::LogAdd(const char *text) {
  ++log_n_;
  snprintf(LogLast(), kLogLen, "%s", text);
  read_last_ = false;
  ++log_rev_;
}

void EditorLink::Line(char *l, size_t n) {
  (void)n;
  char err[96];
  if (Is(l, "HELLO")) {
    char name[24] = "", ver[16] = "";
    const int got = sscanf(l + 5, " %23s %15s", name, ver);
    bool ok = got == 2 && strcmp(name, kEditorName) == 0 && strlen(ver) < sizeof client_;
    for (const char *c = ver; ok && *c; ++c) ok = (*c >= '0' && *c <= '9') || *c == '.';
    ok = ok && ver[0] >= '0' && ver[0] <= '9';
    if (!ok) {
      client_[0] = 0;
      Error("not the isochron editor");
      return;
    }
    memcpy(client_, ver, strlen(ver) + 1);
    char b[96];
    snprintf(b, sizeof b, "OK isochron %s protocol %d format %d slots %d", firmware_, kProtocol, kPresetJsonVersion,
             kUserPresetSlots);
    Reply(b);
    snprintf(last_, sizeof last_, "%s", "");
    ++actions_;
    LogClear();
    return;
  }
  if (!connected()) {
    Error("say HELLO first");
    return;
  }
  if (Is(l, "PING")) {
    Reply("OK");
    return;
  }
  if (Is(l, "INFO")) {
    const size_t len = InfoJson(reply_, sizeof reply_);
    Reply("OK", reply_, len);
    return;
  }
  if (Is(l, "CRASH")) {
    LogStart(Activity::kReading, "Reading crash report...");
    static char text[2048];
    const size_t tn = crash_ ? crash_(text, sizeof text, ctx_) : 0;
    size_t k = 0;
    reply_[k++] = '"';
    for (size_t i = 0; i < tn && k + 8 < sizeof reply_; ++i) {
      const char c = text[i];
      if (c == '"' || c == '\\') { reply_[k++] = '\\'; reply_[k++] = c; }
      else if (c == '\n') { reply_[k++] = '\\'; reply_[k++] = 'n'; }
      else if ((unsigned char)c >= 32) reply_[k++] = c;
    }
    reply_[k++] = '"';
    Reply("OK", reply_, k);
    Done(tn ? "Sent the crash report" : "No crash report");
    return;
  }
  const char *rest = nullptr;
  if (Is(l, "LIST")) {
    size_t k = 0;
    reply_[k++] = '[';
    for (int slot = 1; slot <= kLastFactorySlot; ++slot) {
      if (!store_->Has(slot)) continue;
      char e[64];
      const int w = snprintf(e, sizeof e, "%s{\"slot\":%d,\"name\":\"%s\"%s}", k > 1 ? "," : "", slot,
                             store_->Name(slot), PresetStore::IsFactory(slot) ? ",\"factory\":true" : "");
      if (w > 0 && k + (size_t)w + 2 < sizeof reply_) {
        memcpy(reply_ + k, e, (size_t)w);
        k += (size_t)w;
      }
    }
    reply_[k++] = ']';
    Reply("OK", reply_, k);
    Done("Sent the list");
    return;
  }
  if (Is(l, "GET")) {
    const int slot = SlotArg(l + 3, kLastFactorySlot, &rest);
    if (read_last_ && slot == read_b_ + 1 && !receiving_) {
      read_b_ = slot;
      snprintf(LogLast(), kLogLen, "Reading %02d-%02d...", read_a_, read_b_);
      log_open_ = true;
      ++log_rev_;
      Tell(Activity::kReading);
    } else {
      LogStart(Activity::kReading, "Reading preset %02d...", slot);
      read_a_ = read_b_ = slot;
    }
    if (!slot || !store_->Has(slot)) {
      Error("no preset there");
      return;
    }
    Settings s;
    DefaultSettings(s);
    store_->Load(slot, s);
    const size_t len = PresetToJsonLine(store_->Name(slot), s, reply_, sizeof reply_);
    if (!len) {
      Error("too long");
      return;
    }
    Reply("OK", reply_, len);
    Done("Sent preset %02d", slot);
    read_last_ = true;
    return;
  }
  if (Is(l, "PUT")) {
    const int slot = SlotArg(l + 3, kUserPresetSlots, &rest);
    const long asked = strtol(l + 3, nullptr, 10);
    if (asked > 0 && asked < 100) LogStart(Activity::kWriting, "Writing preset %02d...", (int)asked);
    else LogStart(Activity::kWriting, "Writing preset...");
    if (!slot) {
      Error("slot 1 to 32 is needed");
      return;
    }
    char name[kPresetNameLen + 1] = "";
    Settings s;
    DefaultSettings(s);
    if (!PresetFromJson(rest, strlen(rest), name, s, err, sizeof err)) {
      Error(err);
      return;
    }
    if (!*name) AutoPresetName(s, name, sizeof name);
    char unique[kPresetNameLen + 1];
    auto used = [](int s2, void *st) -> const char * {
      PresetStore *p = (PresetStore *)st;
      return p->Has(s2) ? p->Name(s2) : nullptr;
    };
    if (!UniqueUserName(name, slot, used, store_, unique, sizeof unique)) {
      Error("name already used");
      return;
    }
    const bool renamed = strcmp(unique, name) != 0;
    store_->Save(slot, s, unique, true);
    if (store_->TakeWriteErrors()) {
      Error("not stored (flash)");
      return;
    }
    if (renamed) {
      char head[48];
      snprintf(head, sizeof head, "OK renamed %s", unique);
      Reply(head);
    } else {
      Reply("OK");
    }
    Done("Saved preset %02d", slot);
    if (renamed) {
      char line[kLogLen];
      snprintf(line, sizeof line, "Renamed to %s.", unique);
      LogAdd(line);
    }
    return;
  }
  if (Is(l, "DELETE")) {
    const int slot = SlotArg(l + 6, kUserPresetSlots, &rest);
    const long asked = strtol(l + 6, nullptr, 10);
    if (asked > 0 && asked < 100) LogStart(Activity::kWriting, "Deleting preset %02d...", (int)asked);
    else LogStart(Activity::kWriting, "Deleting preset...");
    if (!slot) {
      Error("slot 1 to 32 is needed");
      return;
    }
    store_->Erase(slot, true);
    if (store_->TakeWriteErrors()) {
      Error("not stored (flash)");
      return;
    }
    Reply("OK");
    Done("Deleted preset %02d", slot);
    return;
  }
  if (Is(l, "SYSTEM")) {
    const char *arg = l + 6;
    while (*arg == ' ') ++arg;
    SetupPrefs p;
    if (hooks_.get_system) hooks_.get_system(p, ctx_);
    if (!*arg) {
      const size_t len = SystemToJson(p, reply_, sizeof reply_);
      if (!len) {
        Error("too long");
        return;
      }
      Reply("OK", reply_, len);
      Done("Sent the system");
      return;
    }
    LogStart(Activity::kWriting, "Writing system...");
    if (!SystemFromJson(arg, strlen(arg), p, err, sizeof err)) {
      Error(err);
      return;
    }
    if (!hooks_.set_system || !hooks_.set_system(p, ctx_)) {
      Error("not stored");
      return;
    }
    Reply("OK");
    Done("Saved the system");
    return;
  }
  if (Is(l, "CURRENT")) {
    const char *arg = l + 7;
    while (*arg == ' ') ++arg;
    static Settings s;
    DefaultSettings(s);
    int from = 0;
    bool changed = false;
    if (hooks_.get_current) hooks_.get_current(s, from, changed, ctx_);
    if (!*arg) {
      const char *name = from > 0 && store_->Has(from) ? store_->Name(from) : "Current";
      const size_t len = CurrentToJson(name, s, from, changed, reply_, sizeof reply_);
      if (!len) {
        Error("too long");
        return;
      }
      Reply("OK", reply_, len);
      Done("Sent the current state");
      return;
    }
    LogStart(Activity::kWriting, "Writing current state...");
    if (!CurrentFromJson(arg, strlen(arg), s, from, err, sizeof err)) {
      Error(err);
      return;
    }
    if (!hooks_.set_current || !hooks_.set_current(s, from, ctx_)) {
      Error("not stored");
      return;
    }
    Reply("OK");
    Done("Saved the current state");
    return;
  }
  if (Is(l, "BACKUP")) {
    LogStart(Activity::kReading, "Reading all presets...");
    const size_t len = PresetListToJson(store_->records(), kUserPresetSlots, reply_, sizeof reply_);
    if (!len) {
      Error("too long");
      return;
    }
    Reply("OK", reply_, len);
    Done("Sent all presets");
    return;
  }
  if (Is(l, "RESTORE")) {
    LogStart(Activity::kWriting, "Restoring presets...");
    const char *t = l + 7;
    while (*t == ' ') ++t;
    static PresetImport res;
    if (!PresetListImport(t, strlen(t), restore_, kUserPresetSlots, res, err, sizeof err, store_->records())) {
      Error(err);
      return;
    }
    snprintf(LogLast(), kLogLen, "Restoring %d presets...", res.taken + res.refused);
    ++log_rev_;
    Tell(Activity::kWriting);
    store_->ReplaceAll(restore_, true);
    if (store_->TakeWriteErrors()) {
      Error("not stored (flash)");
      return;
    }
    size_t k = (size_t)snprintf(reply_, sizeof reply_, "{\"refused\":[");
    char esc[160];
    for (int i = 0; i < res.refused && i < 32; ++i)
      k += (size_t)snprintf(reply_ + k, sizeof reply_ - k, "%s{\"slot\":%d,\"reason\":\"%s\"}", i ? "," : "",
                            res.refusal[i].slot, JsonText(res.refusal[i].why, esc, sizeof esc));
    k += (size_t)snprintf(reply_ + k, sizeof reply_ - k, "],\"renamed\":[");
    for (int i = 0; i < res.renamed && i < 32; ++i)
      k += (size_t)snprintf(reply_ + k, sizeof reply_ - k, "%s{\"slot\":%d,\"name\":\"%s\"}", i ? "," : "",
                            res.rename[i].slot, res.rename[i].name);
    k += (size_t)snprintf(reply_ + k, sizeof reply_ - k, "]}");
    char head[64];
    snprintf(head, sizeof head, "OK stored %d refused %d renamed %d", res.taken, res.refused, res.renamed);
    Reply(head, reply_, k);
    Done("Restored %d presets", res.taken);
    if (res.refused) {
      char *last = log_[(log_n_ - 1) % kLogLines];
      const size_t n = strlen(last);
      if (n >= 4) snprintf(last + n - 4, kLogLen - (n - 4), " %d ok, %d failed.", res.taken, res.refused);
      for (int i = 0; i < res.refused && i < 32; ++i) {
        char line[kLogLen];
        if (res.refusal[i].slot) snprintf(line, sizeof line, "Preset %02d: %s.", res.refusal[i].slot, res.refusal[i].why);
        else snprintf(line, sizeof line, "No slot: %s.", res.refusal[i].why);
        LogAdd(line);
      }
    }
    for (int i = 0; i < res.renamed && i < 32; ++i) {
      char line[kLogLen];
      snprintf(line, sizeof line, "Preset %02d renamed to %s.", res.rename[i].slot, res.rename[i].name);
      LogAdd(line);
    }
    return;
  }
  Error("unknown command");
}

size_t EditorLink::InfoJson(char *out, size_t size) {
  ModuleInfo m;
  if (info_) info_(m, ctx_);
  int used = 0, factory = 0;
  for (int slot = 1; slot <= kLastFactorySlot; ++slot)
    if (store_->Has(slot)) ++(PresetStore::IsFactory(slot) ? factory : used);
  char bad[160] = "";
  size_t b = 0;
  for (int i = 0; i < 32; ++i)
    if (m.unreadable >> i & 1u) b += (size_t)snprintf(bad + b, sizeof bad - b, "%s%d", b ? "," : "", i + 1);
  const int w = snprintf(out, size,
      "{\"firmware\":\"%s\",\"protocol\":%d,\"format\":%d,\"board\":\"%s\",\"cpu_mhz\":%u,"
      "\"serial\":\"%s\",\"cpu_temp_c\":%.1f,\"uptime_s\":%lu,"
      "\"presets\":{\"used\":%d,\"slots\":%d,\"factory\":%d,\"loaded\":%d,\"unreadable\":[%s]},"
      "\"memory\":{\"used_kb\":%lu,\"total_kb\":%lu,\"state\":\"%s\"},"
      "\"calibration\":\"%s\",\"crash_report\":%s}",
      firmware_, kProtocol, kPresetJsonVersion, m.board, (unsigned)m.cpu_mhz, m.serial, (double)m.cpu_temp_c,
      (unsigned long)m.uptime_s, used, kUserPresetSlots, factory, m.loaded, bad, (unsigned long)m.mem_used_kb,
      (unsigned long)m.mem_total_kb, m.mem_state, m.calibration, m.crash_report ? "true" : "false");
  return w > 0 && (size_t)w < size ? (size_t)w : 0;
}

}  // namespace tt
