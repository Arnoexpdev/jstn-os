#include "crash_report.h"

#include <cinttypes>
#include <cstdio>

namespace {

const char* describe(diagnostics::CrashRecovery state) {
  switch (state) {
    case diagnostics::CrashRecovery::notRun:
      return "not_run";
    case diagnostics::CrashRecovery::absent:
      return "absent";
    case diagnostics::CrashRecovery::valid:
      return "valid";
    case diagnostics::CrashRecovery::corrupt:
      return "corrupt";
    case diagnostics::CrashRecovery::inaccessible:
      return "inaccessible";
  }
  return "inaccessible";
}

bool isHex(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

// The SDK summary stores the first 16 hex characters of the crashing
// ELF SHA-256 as a NUL-terminated string, or an empty string when the
// identity was never recorded.
bool validElfIdentity(const char (&elfSha256)[17]) {
  for (size_t i = 0; i < sizeof(elfSha256) - 1; ++i) {
    if (!isHex(elfSha256[i])) return false;
  }
  return elfSha256[sizeof(elfSha256) - 1] == '\0';
}

}  // namespace

namespace diagnostics {

size_t formatCrashLine(char* line, size_t size, uint64_t uptimeMs,
                       int32_t resetReason, uint32_t readUs,
                       const CrashReport& report) {
  if (line == nullptr || size == 0) return 0;

  auto state = report.state;
  const bool elfKnown = validElfIdentity(report.elfSha256);
  if (state == CrashRecovery::valid && !elfKnown) state = CrashRecovery::corrupt;
  const bool valid = state == CrashRecovery::valid;
  const char* provenance = "none";
  if (valid && report.runningElfKnown) {
    provenance = report.elfMatchesRunningBuild ? "matched" : "mismatch";
  }
  const int length = std::snprintf(
      line, size,
      "crash uptime_ms=%" PRIu64 " reset=%" PRId32 " state=%s provenance=%s"
      " elf=%s dump_bytes=%" PRIu32 " read_us=%" PRIu32 "\n",
      uptimeMs, resetReason, describe(state), provenance,
      valid ? report.elfSha256 : "unknown", report.dumpBytes, readUs);
  if (length <= 0 || static_cast<size_t>(length) >= size) return 0;
  return static_cast<size_t>(length);
}

}  // namespace diagnostics
