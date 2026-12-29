#pragma once

#include <cstddef>
#include <cstdint>

namespace diagnostics {

// Outcome of one boot-time crash-evidence recovery attempt.
enum class CrashRecovery : uint8_t {
  notRun,        // structured logging is disabled in this build
  absent,        // partition is blank; no crash dump was stored
  valid,         // dump present and checksum-verified
  corrupt,       // dump present but failed its checksum
  inaccessible   // partition lookup or flash read failed
};

// Bounded, safe summary of the retained crash evidence. It never carries
// task stacks, register contents or user payload. The ELF identity is the
// SHA-256 prefix baked into the crashing application image by esptool.
struct CrashReport {
  CrashRecovery state = CrashRecovery::notRun;
  bool runningElfKnown = false;
  bool elfMatchesRunningBuild = false;  // compares the 64-bit ELF prefixes
  char elfSha256[17]{};                 // hex prefix + NUL, copied from the SDK summary
  uint32_t dumpBytes = 0;               // dump size in flash including checksum, when known
};

// Format one safe `crash` record. The line stays bounded, carries no user
// payload, and reports incomplete captures as an explicit limitation.
// Returns the number of characters written, or 0 when the buffer is too
// small or an argument is invalid.
size_t formatCrashLine(char* line, size_t size, uint64_t uptimeMs,
                       int32_t resetReason, uint32_t readUs, const CrashReport& report);

}  // namespace diagnostics
