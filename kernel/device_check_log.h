// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <atomic>
#include <cerrno>
#include <chrono>
#include <string_view>
#include <sys/uio.h>

#include "log.h"

// Opt-in, one macOS boot. Only emit constants and bounded numeric fields.
// Do not enable trap tracing: it would also print arbitrary guest buffers.
namespace idroid::device_check {
using std::string_view;
inline bool enabled = false;
inline const char* current = nullptr;
inline std::atomic<unsigned> lines{0};
inline std::atomic<bool> seen_stderr{false};
inline int64_t start_ms = 0;

inline const char* daemon(string_view path) {
  if (!path.starts_with("/System/Library/") && !path.starts_with("/usr/libexec/") &&
      !path.starts_with("/usr/sbin/")) return nullptr;
  auto base = path.substr(path.rfind('/') + 1);
  for (auto name : {"devicecheckd", "mobileactivationd", "securityd", "trustd"})
    if (base == name) return name;
  return nullptr;
}

inline const char* process(string_view path) {
  if (path.ends_with("/ChatGPT.app/Contents/MacOS/ChatGPT")) return "ChatGPT";
  return daemon(path);
}

inline int64_t now_ms() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

inline void event(const char* name, int pid, const char* label, int code = 0) {
  if (!name) return;
  int saved = errno;
  logf("device-check +%lldms %s pid=%d %s %d", static_cast<long long>(now_ms() - start_ms),
       name, pid, label, code);
  errno = saved;
}

inline void exec(const char* path, int pid) {
  if (!enabled) return;
  current = daemon(path);
  lines.store(0, std::memory_order_relaxed);
  seen_stderr.store(false, std::memory_order_relaxed);
  event(process(path), pid, "exec");
}

struct Signal {
  const char* name = nullptr;
  int code = 0;
};

// Parse only a numeric NSError code immediately following a known domain.
// Do not copy error descriptions, URLs, headers or arbitrary domain names.
inline Signal classify(string_view s) {
  for (const auto domain : {"com.apple.MobileActivation.ErrorDomain", "DCErrorDomain",
                            "NSURLErrorDomain", "NSPOSIXErrorDomain", "NSOSStatusErrorDomain",
                            "NSCocoaErrorDomain", "kCFErrorDomainCFNetwork"}) {
    size_t pos = s.find(domain);
    if (pos == s.npos) continue;
    auto tail = s.substr(pos + string_view(domain).size());
    if (!tail.starts_with(" Code=")) continue;
    tail.remove_prefix(6);
    bool negative = tail.starts_with('-');
    if (negative) tail.remove_prefix(1);
    int64_t code = 0;
    size_t n = 0;
    while (n < tail.size() && tail[n] >= '0' && tail[n] <= '9') {
      code = code * 10 + (tail[n++] - '0');
      if (code > 2147483647) return {};
    }
    if (n && (n == tail.size() || string_view(" \t\r\n,;)}]").find(tail[n]) != s.npos))
      return {domain, static_cast<int>(negative ? -code : code)};
  }
  if (s.find("UCRT") != s.npos) return {"ucrt"};
  if (s.find("Failed to fetch client certificate") != s.npos) return {"certificate-failed"};
  if (s.find("timed out") != s.npos || s.find("timeout") != s.npos) return {"timeout"};
  if (s.find("DeviceCheck") != s.npos || s.find("devicecheck") != s.npos) return {"device-check"};
  return {};
}

// A single writev can split the domain and code across iovecs. Never dereference
// guest pointers directly. Only inspect the prefix of each stderr write.
template <class Copy>
inline void observe(int pid, const iovec* vec, int count, Copy copy) {
  if (!current || lines.load(std::memory_order_relaxed) >= 128) return;
  char buf[2048];
  size_t used = 0;
  for (int i = 0; i < count && used < sizeof buf; ++i) {
    size_t n = vec[i].iov_len;
    if (n > sizeof buf - used) n = sizeof buf - used;
    if (n && !copy(buf + used, reinterpret_cast<uintptr_t>(vec[i].iov_base), n)) return;
    used += n;
  }
  if (!used) return;
  if (!seen_stderr.exchange(true, std::memory_order_relaxed)) event(current, pid, "stderr");
  auto signal = classify({buf, used});
  if (!signal.name) return;
  unsigned index = lines.fetch_add(1, std::memory_order_relaxed);
  if (index < 128) event(current, pid, signal.name, signal.code);
  if (index == 127) event(current, pid, "limit");
}
}  // namespace idroid::device_check
