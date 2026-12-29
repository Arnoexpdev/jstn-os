#include "runtime_metrics.h"

#include <cinttypes>
#include <cstdio>
#include <limits>

namespace diagnostics {

void TimingStats::record(uint32_t durationUs) {
  lastUs = durationUs;
  if (durationUs > maxUs) maxUs = durationUs;
  if (count == std::numeric_limits<uint32_t>::max()) return;

  ++count;
  size_t bucket = 0;
  while (bucket < kTimingBuckets - 1 && durationUs > kTimingBoundsUs[bucket]) ++bucket;
  ++buckets[bucket];
}

int formatTiming(char* line, size_t size, uint64_t uptimeMs, Timing timing,
                 const TimingStats& stats) {
  constexpr const char* names[] = {
      "key_read", "touch_read", "modem_poll", "modem_gap", "full_frame",
      "partial_frame", "input_frame", "storage_read", "storage_write",
  };
  static_assert(sizeof(names) / sizeof(names[0]) == kTimingCount, "Timing names out of sync");
  const auto* name = names[static_cast<size_t>(timing)];
  if (stats.count == 0) {
    return std::snprintf(line, size, "perf t_ms=%" PRIu64 " metric=%s n=0 us=na\n",
                         uptimeMs, name);
  }
  return std::snprintf(line, size,
      "perf t_ms=%" PRIu64 " metric=%s n=%" PRIu32 " last_us=%" PRIu32
      " max_us=%" PRIu32 " buckets=%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32
      ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 "\n",
      uptimeMs, name, stats.count, stats.lastUs, stats.maxUs,
      stats.buckets[0], stats.buckets[1], stats.buckets[2], stats.buckets[3],
      stats.buckets[4], stats.buckets[5], stats.buckets[6], stats.buckets[7], stats.buckets[8]);
}

}  // namespace diagnostics
