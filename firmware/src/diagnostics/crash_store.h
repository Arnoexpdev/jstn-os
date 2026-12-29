#pragma once

#include "crash_report.h"

// Board-only crash-evidence inspection against the SDK core-dump partition.
// Guarded so host test builds never link the ESP-IDF headers.
#ifdef ESP_PLATFORM

namespace diagnostics {

// Check the SDK core-dump partition once per boot. Read-only: it never
// erases or writes the partition.
CrashReport inspectCrash();

}  // namespace diagnostics

#endif  // ESP_PLATFORM
