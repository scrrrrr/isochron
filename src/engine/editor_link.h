// isochron – the web editor link over USB Serial Copyright (C) 2026 isochron
// contributors – GPLv3, see LICENSE
//
// Lines of text, one command each, answered by one line starting "OK" or "ERR".
// JSON travels on the same line, written without line breaks. See docs/EDITOR_LINK.md.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "engine/settings.h"

namespace tt {

class PresetStore;

// What the module tells the editor about itself (INFO). Filled by the firmware;
// the preset counts come from the store.
struct ModuleInfo {
  const char *board = "";
  uint16_t cpu_mhz = 0;
  char serial[12] = "";         // the Teensy's serial number, as on USB
  float cpu_temp_c = 0.0f;
  uint32_t uptime_s = 0;
  int loaded = 0;               // preset loaded last, 0 = none
  uint32_t unreadable = 0;      // bit n−1 = preset n could not be read
  uint32_t mem_used_kb = 0, mem_total_kb = 0;
  const char *mem_state = "ok";     // "ok", "damaged", "no memory"
  const char *calibration = "none";  // "ok", "cv default", "none"
  bool crash_report = false;    // a crash report is waiting (CRASH reads it)
};

// The module's own state beyond the presets, from the firmware. A setter returns
// false if the value could not be stored.
struct ModuleHooks {
  void (*get_system)(SetupPrefs &p, void *ctx) = nullptr;
  bool (*set_system)(const SetupPrefs &p, void *ctx) = nullptr;
  void (*get_current)(Settings &s, int &from, bool &changed, void *ctx) = nullptr;
  bool (*set_current)(const Settings &s, int from, void *ctx) = nullptr;
};

class EditorLink {
public:
  // 2: CURRENT for the Current State (1: ACTIVE), HELLO may carry a title for the display
  static constexpr int kProtocol = 2;
  static constexpr size_t kMaxLine = 80 * 1024;  // a RESTORE carries the whole list
  using Out = void (*)(const char *text, size_t len, void *ctx);
  // What the link is about to do, for the screen; called before the work starts.
  enum class Activity : uint8_t { kReceiving, kReading, kWriting };
  using Busy = void (*)(Activity what, void *ctx);

  void Begin(PresetStore *store, const char *firmware, Out out, void *ctx);
  void SetBusy(Busy busy) { busy_ = busy; }  // optional
  // INFO and CRASH; without them INFO gives only the preset counts, CRASH nothing.
  using InfoFn = void (*)(ModuleInfo &info, void *ctx);
  using CrashFn = size_t (*)(char *text, size_t size, void *ctx);  // plain text, cleared once read
  void SetModule(InfoFn info, CrashFn crash) { info_ = info; crash_ = crash; }
  void SetHooks(const ModuleHooks &h) { hooks_ = h; }
  // The name the editor gives in HELLO; anything else is not taken for the editor.
  static constexpr const char *kEditorName = "isochron-editor";
  void Feed(char c);       // a byte from the computer
  void Reset();            // the port was closed: the editor says HELLO again
  bool connected() const { return *client_ != 0; }
  const char *client() const { return client_; }  // the editor's version, e.g. "1.0"
  const char *last() const { return last_; }      // for the screen, e.g. "Saved preset 07"
  uint32_t actions() const { return actions_; }   // counts up with every command done
  // The log for the screen: one line per action, newest last, "Writing preset 09..."
  // finished in place with " ok." or " failed." and the reason on the next line. Reads
  // in a row merge ("Reading 01-05... ok."); LIST, INFO and PING are not logged. Cleared
  // by HELLO and Reset.
  static constexpr int kLogLines = 32, kLogLen = 48;
  int log_count() const { return log_n_ < kLogLines ? log_n_ : kLogLines; }
  const char *log_line(int i) const;  // 0 = oldest kept
  uint32_t log_rev() const { return log_rev_; }  // counts up with every change of the log

private:
  void Line(char *l, size_t n);
  void Reply(const char *head, const char *body = nullptr, size_t body_len = 0);
  void Error(const char *why);
  void Done(const char *fmt, int slot = 0);
  void Tell(Activity what) { if (busy_ && connected()) busy_(what, ctx_); }
  // Log: a new line "<text>..." (or the "Receiving..." line taken over), told to the screen
  // before the work starts; LogEnd finishes it; LogAdd adds a finished line.
  void LogStart(Activity what, const char *fmt, int a = 0, int b = 0);
  void LogEnd(bool ok, const char *why = nullptr);
  void LogAdd(const char *text);
  void LogClear();
  char *LogLast() { return log_[(log_n_ - 1) % kLogLines]; }
  size_t InfoJson(char *out, size_t size);

  PresetStore *store_ = nullptr;
  const char *firmware_ = "";
  Out out_ = nullptr;
  Busy busy_ = nullptr;
  InfoFn info_ = nullptr;
  CrashFn crash_ = nullptr;
  ModuleHooks hooks_;
  void *ctx_ = nullptr;
  size_t n_ = 0;
  bool overflow_ = false;
  char client_[12] = "";
  char last_[48] = "";
  uint32_t actions_ = 0;
  char log_[kLogLines][kLogLen] = {};
  int log_n_ = 0;
  uint32_t log_rev_ = 0;
  bool log_open_ = false;   // the last line waits for " ok." / " failed."
  bool receiving_ = false;  // the last line is "Receiving..."
  bool read_last_ = false;  // the last line is a finished read of read_a_–read_b_
  int read_a_ = 0, read_b_ = 0;
};

}  // namespace tt
