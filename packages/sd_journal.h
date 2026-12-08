//
// @file packages/sd_journal.h
// @brief SD journal + upload cursor (used by sd.yaml and sync.yaml)
// @author CmPi <github.com/CmPi>
//
// Layout on the card (8.3 names, FAT without long file names is fine):
//   BOOT.TXT          boot counter, incremented once per boot
//   SYNC.TXT          "<file> <offset>" per file: bytes already uploaded
//   log/YYYYMMDD.CSV  journal, UTC day, clock known
//   log/Bnnnnn.CSV    journal, clock unknown (boot nnnnn, no SNTP yet)
//   sent/             fully uploaded journal files
//
// Line format:  ts;boot;up;key;value
//   ts    ISO-8601 UTC ("2026-12-07T19:30:00Z") or empty when unknown
//   boot  boot counter, up = seconds since that boot
//   -> lines without ts are dated by the server from other lines of the
//      same boot that have both ts and up (ts - up = boot time).
//
#pragma once

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef ESP_PLATFORM
#include <esp_timer.h>
#else
#include <chrono>
#endif

namespace sdj {

struct State {
  std::string mount = "/sdcard";
  long boot = -1;
  std::string active;     // journal file written last
  std::vector<std::pair<std::string, long>> cursors;  // bytes acknowledged per file
  bool sync_loaded = false;
  std::string pending_file;  // batch waiting for the server's 200
  size_t pending = 0;
};

inline State &st() {
  static State s;
  return s;
}

inline void set_mount(const char *m) { st().mount = m; }

inline std::string path(const std::string &rel) { return st().mount + "/" + rel; }

inline bool exists(const std::string &rel) {
  struct stat sb;
  return stat(path(rel).c_str(), &sb) == 0;
}

inline bool ensure_dir(const std::string &rel) {
  return mkdir(path(rel).c_str(), 0775) == 0 || errno == EEXIST;
}

// 64-bit uptime: does not wrap after 49 days like millis()
inline uint32_t uptime_s() {
#ifdef ESP_PLATFORM
  return (uint32_t) (esp_timer_get_time() / 1000000LL);
#else
  using namespace std::chrono;
  static const auto t0 = steady_clock::now();
  return (uint32_t) duration_cast<seconds>(steady_clock::now() - t0).count();
#endif
}

// Boot counter kept on the SD card (not in flash). Read + incremented on
// first use in this boot.
inline long boot_id() {
  State &s = st();
  if (s.boot >= 0) return s.boot;
  long n = 0;
  if (FILE *f = fopen(path("BOOT.TXT").c_str(), "r")) {
    if (fscanf(f, "%ld", &n) != 1) n = 0;
    fclose(f);
  }
  n++;
  if (FILE *f = fopen(path("BOOT.TXT").c_str(), "w")) {
    fprintf(f, "%ld\n", n);
    fclose(f);
  }
  s.boot = n;
  return n;
}

inline std::string boot_file() {
  char b[16];
  snprintf(b, sizeof(b), "B%05ld.CSV", boot_id() % 100000);
  return b;
}

// date: "YYYYMMDD" (UTC) or "" ; ts: ISO UTC or ""
inline bool journal_append(const std::string &date, const std::string &ts,
                           const std::string &key, float value) {
  if (!ensure_dir("log")) return false;
  std::string name = date.empty() ? boot_file() : date + ".CSV";
  st().active = name;
  char line[96];
  int n = snprintf(line, sizeof(line), "%s;%ld;%lu;%s;%.2f\n", ts.c_str(), boot_id(),
                   (unsigned long) uptime_s(), key.c_str(), value);
  if (n <= 0 || n >= (int) sizeof(line)) return false;
  FILE *f = fopen(path("log/" + name).c_str(), "a");
  if (f == nullptr) return false;
  bool ok = fputs(line, f) >= 0;
  return (fclose(f) == 0) && ok;
}

// ---------------------------------------------------------------- upload
// SYNC.TXT holds one "<file> <offset>" line per journal file still in log/.

inline long &cursor(const std::string &file) {
  State &s = st();
  for (auto &c : s.cursors)
    if (c.first == file) return c.second;
  s.cursors.push_back({file, 0});
  return s.cursors.back().second;
}

inline void sync_load() {
  State &s = st();
  if (s.sync_loaded) return;
  s.sync_loaded = true;
  if (FILE *f = fopen(path("SYNC.TXT").c_str(), "r")) {
    char name[32];
    long off;
    while (fscanf(f, "%31s %ld", name, &off) == 2) cursor(name) = off;
    fclose(f);
  }
}

inline void sync_save() {
  if (FILE *f = fopen(path("SYNC.TXT").c_str(), "w")) {
    for (auto &c : st().cursors) fprintf(f, "%s %ld\n", c.first.c_str(), c.second);
    fclose(f);
  }
}

// A file the journal may still append to must not be archived.
inline bool is_current(const std::string &name, const std::string &today) {
  if (name == st().active) return true;
  if (today.empty()) return true;  // clock unknown: archive nothing
  return name == today + ".CSV";
}

// Journal files in log/, finished files first (oldest first), then current
inline std::vector<std::string> log_files(const std::string &today) {
  std::vector<std::string> done, cur;
  if (DIR *d = opendir(path("log").c_str())) {
    while (dirent *e = readdir(d)) {
      std::string n = e->d_name;
      if (n.size() < 5 || strcasecmp(n.c_str() + n.size() - 4, ".CSV") != 0) continue;
      (is_current(n, today) ? cur : done).push_back(n);
    }
    closedir(d);
  }
  std::sort(done.begin(), done.end());
  std::sort(cur.begin(), cur.end());
  done.insert(done.end(), cur.begin(), cur.end());
  return done;
}

// Move a fully uploaded file to sent/ (append if a file with that name is
// already there, e.g. a day file that got lines after a reboot).
inline bool archive(const std::string &name) {
  ensure_dir("sent");
  std::string from = path("log/" + name), to = path("sent/" + name);
  bool ok = rename(from.c_str(), to.c_str()) == 0;
  if (!ok) {
    FILE *in = fopen(from.c_str(), "r");
    FILE *out = fopen(to.c_str(), "a");
    ok = in && out;
    char buf[256];
    size_t n;
    while (ok && (n = fread(buf, 1, sizeof(buf), in)) > 0) ok = fwrite(buf, 1, n, out) == n;
    if (in) fclose(in);
    if (out) fclose(out);
    ok = ok && remove(from.c_str()) == 0;
  }
  if (ok) {
    auto &v = st().cursors;
    for (size_t i = 0; i < v.size(); i++)
      if (v[i].first == name) { v.erase(v.begin() + i); break; }
  }
  return ok;
}

// Fill `out` with up to max_lines complete lines (<= max_bytes) not yet
// acknowledged. Returns false when there is nothing to send right now.
// today: "YYYYMMDD" (UTC) or "" if the clock is unknown.
inline bool sync_next(const std::string &today, size_t max_lines, size_t max_bytes,
                      std::string &out, std::string &file) {
  State &s = st();
  sync_load();
  out.clear();
  s.pending = 0;
  bool changed = false;
  for (const std::string &name : log_files(today)) {
    long &off = cursor(name);
    FILE *f = fopen(path("log/" + name).c_str(), "r");
    if (f == nullptr) continue;
    if (fseek(f, 0, SEEK_END) == 0 && ftell(f) < off) off = 0;  // file replaced
    fseek(f, off, SEEK_SET);
    char buf[160];
    size_t lines = 0;
    while (lines < max_lines && fgets(buf, sizeof(buf), f) != nullptr) {
      size_t n = strlen(buf);
      if (n == 0 || buf[n - 1] != '\n') break;  // partial line (power cut)
      if (out.size() + n > max_bytes) break;
      out.append(buf, n);
      lines++;
    }
    fclose(f);
    if (!out.empty()) {
      s.pending = out.size();
      s.pending_file = name;
      file = name;
      if (changed) sync_save();
      return true;
    }
    if (!is_current(name, today)) {
      archive(name);  // fully sent (a trailing partial line is dropped)
      changed = true;
    }
  }
  if (changed) sync_save();
  return false;
}

// Server answered 200 for the last batch
inline void sync_commit() {
  State &s = st();
  if (s.pending > 0) cursor(s.pending_file) += (long) s.pending;
  s.pending = 0;
  sync_save();
}

// Batch failed: it will be sent again
inline void sync_abort() { st().pending = 0; }

}  // namespace sdj
