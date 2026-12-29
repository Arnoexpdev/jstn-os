#pragma once

#include <cstddef>
#include <cstdint>

namespace diagnostics {

enum class Timing : uint8_t {
  keyRead, touchRead, modemPoll, modemGap, fullFrame, partialFrame, inputFrame,
  storageRead, storageWrite, count
};

constexpr size_t kTimingCount = static_cast<size_t>(Timing::count);
constexpr uint32_t kTimingBoundsUs[] = {100, 1000, 10000, 20000, 100000, 500000, 1000000, 3000000};
constexpr size_t kTimingBuckets = sizeof(kTimingBoundsUs) / sizeof(kTimingBoundsUs[0]) + 1;

struct TimingStats {
  uint32_t count = 0;
  uint32_t lastUs = 0;
  uint32_t maxUs = 0;
  uint32_t buckets[kTimingBuckets]{};

  void record(uint32_t durationUs);
};

constexpr uint32_t elapsed32(uint32_t end, uint32_t start) {
  return end - start;
}

int formatTiming(char* line, size_t size, uint64_t uptimeMs, Timing timing,
                 const TimingStats& stats);

}  // namespace diagnostics
