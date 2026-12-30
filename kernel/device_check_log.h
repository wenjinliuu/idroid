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
inline std::atomic<bool> seen_unsupported{false};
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
  seen_unsupported.store(false, std::memory_order_relaxed);
  event(process(path), pid, "exec");
}

inline void ref_unsupported(int pid) {
  if (current && !seen_unsupported.exchange(true, std::memory_order_relaxed))
    event(current, pid, "aks-ref-unsupported");
}

struct Signal {
  const char* name = nullptr;
  int code = 0;
};

// Keep only fixed domains and their integer codes. A single NSError may
// contain another one (e.g. a network failure inside a DeviceCheck error).
inline Signal domain_error(string_view s, const char* domain) {
  const size_t length = string_view(domain).size();
  for (size_t pos = s.find(domain); pos != s.npos; pos = s.find(domain, pos + length)) {
    if (pos && string_view("= \t\r\n([{<:\"'").find(s[pos - 1]) == s.npos) continue;
    auto tail = s.substr(pos + length);
    if (tail.starts_with(" Code=") || tail.starts_with(" code ")) tail.remove_prefix(6);
    else if (tail.starts_with(" error ")) tail.remove_prefix(7);
    else continue;
    bool negative = tail.starts_with('-');
    if (negative) tail.remove_prefix(1);
    int64_t code = 0;
    size_t n = 0;
    while (n < tail.size() && n < 10 && tail[n] >= '0' && tail[n] <= '9')
      code = code * 10 + (tail[n++] - '0');
    if (n && code <= 2147483647 && (n == tail.size() || tail.substr(n).starts_with(".)") ||
        string_view(" \t\r\n,;)}]").find(tail[n]) != s.npos))
      return {domain, static_cast<int>(negative ? -code : code)};
  }
  return {};
}

// Keyword matches never imply a return code. In particular the process
// name in the prefix of a log message can account for a DeviceCheck match.
inline const char* keyword(string_view s) {
  if (s.find("ucrt is unavailable") != s.npos) return "ucrt-unavailable";
  if (s.find("failed to fetch client certificate") != s.npos) return "certificate-failed";
  if (s.find("ucrt") != s.npos) return "ucrt";
  if (s.find("failed to fetch value for entitlement") != s.npos ||
      s.find("missing entitlement") != s.npos) return "entitlement-missing";
  if (s.find("featureunsupported") != s.npos || s.find("not supported") != s.npos ||
      s.find("unsupported") != s.npos) return "unsupported";
  if (s.find("failed to generate token") != s.npos ||
      s.find("token generation failed") != s.npos) return "token-failed";
  if (s.find("timed out") != s.npos || s.find("timeout") != s.npos) return "timeout";
  if (s.find("connection invalidated") != s.npos ||
      s.find("connection interrupted") != s.npos) return "connection-lost";
  if (s.find("devicecheck") != s.npos || s.find("appattest") != s.npos) {
    if (s.find("failed") != s.npos || s.find("failure") != s.npos ||
        s.find("denied") != s.npos) return "failure-mention";
    return "dc-mention";
  }
  return nullptr;
}

inline void record(int pid, Signal signal) {
  unsigned index = lines.fetch_add(1, std::memory_order_relaxed);
  if (index < 128) event(current, pid, signal.name, signal.code);
  if (index == 127) event(current, pid, "limit");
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
  // A code ending at the capture boundary might be a partial number.
  if (used == sizeof buf) buf[used - 1] = '?';
  bool matched = false;
  for (const auto domain : {"com.apple.devicecheck.error", "DCErrorDomain",
                            "com.apple.MobileActivation.ErrorDomain", "NSURLErrorDomain",
                            "NSPOSIXErrorDomain", "NSOSStatusErrorDomain", "NSCocoaErrorDomain",
                            "kCFErrorDomainCFNetwork"}) {
    auto signal = domain_error({buf, used}, domain);
    if (signal.name) {
      record(pid, signal);
      matched = true;
    }
  }
  for (size_t i = 0; i < used; ++i)
    if (buf[i] >= 'A' && buf[i] <= 'Z') buf[i] += 'a' - 'A';
  const char* label = keyword({buf, used});
  if (label && !(matched && (string_view(label) == "dc-mention" ||
                             string_view(label) == "failure-mention")))
    record(pid, {label});
}
}  // namespace idroid::device_check
