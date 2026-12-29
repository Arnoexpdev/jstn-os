#pragma once

#include "../records/files.h"

namespace diagnostics {
// The wire schema accepts only counters and numeric reason codes.
struct ExportSummary {
  uint32_t resetCode = 0;
  uint32_t wakeCode = 0;
  uint32_t dropped = 0;
  uint32_t queuePeak = 0;
  uint32_t heapLow = 0;
  uint32_t maxFullFrameUs = 0;
  uint32_t maxInputFrameUs = 0;
  uint32_t maxModemGapUs = 0;
};

constexpr uint8_t exportSlots = 4;
constexpr size_t exportMaxBytes = 512;

// One explicit call replaces one named slot. The caller selects the slot
// and supplies the currently mounted, authorized destination.
records::Status exportSummary(records::Files& destination, uint8_t slot,
                              const ExportSummary& summary);
records::Status verifyExport(records::Files& source, uint8_t slot);
}
