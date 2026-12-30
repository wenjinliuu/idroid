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
  constexpr auto dc = "com.apple.devicecheck.error";
  assert(!domain_error("Error Domain=unknown Code=123", dc).name);
  assert(!domain_error("invalid.com.apple.devicecheck.error Code=12", dc).name);
  assert(!domain_error("DCErrorDomain Code=0001abcd", "DCErrorDomain").name);
  assert(!domain_error("DCErrorDomain Code=999999999999999", "DCErrorDomain").name);
  assert(domain_error("Error Domain=com.apple.MobileActivation.ErrorDomain Code=-6",
                      "com.apple.MobileActivation.ErrorDomain").code == -6);
  assert(domain_error("(com.apple.devicecheck.error error 1.)", dc).code == 1);
  assert(domain_error("com.apple.devicecheck.error code 3", dc).code == 3);
  assert(!strcmp(keyword("failed to fetch client certificate."), "certificate-failed"));
  assert(!strcmp(keyword("timed out waiting"), "timeout"));
  assert(!strcmp(keyword("devicecheckd: missing entitlement"), "entitlement-missing"));
  assert(!strcmp(keyword("devicecheckd: featureunsupported"), "unsupported"));
  vec[0].iov_base = nullptr;
  observe(837, vec, 2, copy);
  assert(lines == 1);
  vec[0].iov_base = a;
  for (int i = 0; i < 150; ++i) observe(837, vec, 2, copy);
  assert(lines == 128);
  exec(path, 839);
  ref_unsupported(839);
  ref_unsupported(839);
  assert(idroid::output.find("aks-ref-unsupported") != std::string::npos);
  assert(idroid::output.find("aks-ref-unsupported") == idroid::output.rfind("aks-ref-unsupported"));
  std::string clipped(2048 - strlen(" NSURLErrorDomain Code=-10"), 'x');
  clipped += " NSURLErrorDomain Code=-1001";
  iovec partial{clipped.data(), clipped.size()};
  observe(839, &partial, 1, copy);
  assert(!lines);
  char prefix[] = "devicecheckd: <PRIVATE>";
  char nested[] = "com.apple.devicecheck.error: Error Domain=com.apple.devicecheck.error Code=0 "
                  "UserInfo={Error Domain=NSURLErrorDomain Code=-1009 PRIVATE} UCRT is unavailable";
  iovec tag{prefix, strlen(prefix)}, error{nested, strlen(nested)};
  observe(839, &tag, 1, copy);
  observe(839, &error, 1, copy);
  assert(lines == 4 && idroid::output.find("PRIVATE") == std::string::npos);
  exec("/Applications/ChatGPT.app/Contents/MacOS/ChatGPT", 838);
  assert(!current);
  ref_unsupported(838);
  observe(838, vec, 2, copy);
  assert(!lines && idroid::output.ends_with("ChatGPT pid=838 exec 0\n"));
  printf("%s", idroid::output.c_str());
}
