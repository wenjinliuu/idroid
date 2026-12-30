// SPDX-License-Identifier: GPL-3.0-or-later
#include "../../kernel/device_check_log.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

namespace idroid {
static std::string output;
void logf(const char* fmt, ...) {
  char b[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  output += b;
  output += '\n';
}
}

int main() {
  using namespace idroid::device_check;
  constexpr auto path = "/System/Library/PrivateFrameworks/DeviceCheckInternal.framework/devicecheckd";
  assert(daemon(path) && daemon("/usr/libexec/mobileactivationd"));
  assert(daemon("/usr/sbin/securityd") && daemon("/usr/libexec/trustd"));
  assert(!daemon("/tmp/devicecheckd") && !daemon("/usr/libexec/trustd-extra"));
  assert(!daemon("/Applications/ChatGPT.app/Contents/MacOS/ChatGPT"));
  exec(path, 1);
  assert(!current && idroid::output.empty());
  enabled = true;
  start_ms = now_ms();
  exec(path, 837);
  assert(current);
  char a[] = "Authorization: Bearer PRIVATE Error Domain=NSURLEr";
  char b[] = "rorDomain Code=-1001 \"PRIVATE\"";
  iovec vec[] = {{a, strlen(a)}, {b, strlen(b)}};
  auto copy = [](void* dst, uintptr_t src, size_t n) {
    if (!src) return false;
    memcpy(dst, reinterpret_cast<void*>(src), n);
    return true;
  };
  observe(837, vec, 2, copy);
  assert(idroid::output.find("NSURLErrorDomain -1001") != std::string::npos);
  assert(idroid::output.find("PRIVATE") == std::string::npos);
  assert(!classify("Error Domain=unknown Code=123").name);
  assert(!classify("DCErrorDomain Code=0001abcd").name);
  assert(!classify("DCErrorDomain Code=999999999999999").name);
  assert(classify("Error Domain=com.apple.MobileActivation.ErrorDomain Code=-6").code == -6);
  assert(!strcmp(classify("Failed to fetch client certificate.").name, "certificate-failed"));
  assert(!strcmp(classify("timed out waiting").name, "timeout"));
  vec[0].iov_base = nullptr;
  observe(837, vec, 2, copy);
  assert(lines == 1);
  vec[0].iov_base = a;
  for (int i = 0; i < 150; ++i) observe(837, vec, 2, copy);
  assert(lines == 128);
  exec("/Applications/ChatGPT.app/Contents/MacOS/ChatGPT", 838);
  assert(!current);
  observe(838, vec, 2, copy);
  assert(!lines && idroid::output.ends_with("ChatGPT pid=838 exec 0\n"));
  printf("%s", idroid::output.c_str());
}
