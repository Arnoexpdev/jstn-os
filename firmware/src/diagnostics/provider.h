#pragma once

#include <cstddef>
#include <cstdio>
#include <cstdint>

namespace diagnostics {
struct MemorySample {
  bool known = false;
  size_t freeBytes = 0;
  size_t minimumBytes = 0;
  size_t largestBytes = 0;
  size_t externalFreeBytes = 0;
  size_t externalTotalBytes = 0;
  unsigned long stackMinimumBytes = 0;
  uint32_t collectionUs = 0;
};

inline int formatMemory(char* line, size_t size, unsigned long long uptimeMs,
                        const MemorySample& sample) {
  if (!sample.known) {
    return std::snprintf(line, size, "perf t_ms=%llu metric=memory state=unavailable\n", uptimeMs);
  }
  return std::snprintf(line, size,
      "perf t_ms=%llu metric=memory internal_free=%zu internal_min=%zu largest=%zu"
      " psram=%s psram_free=%zu psram_total=%zu stack_min=%lu collect_us=%lu\n",
      uptimeMs, sample.freeBytes, sample.minimumBytes, sample.largestBytes,
      sample.externalTotalBytes ? "ready" : "unavailable", sample.externalFreeBytes,
      sample.externalTotalBytes, sample.stackMinimumBytes,
      static_cast<unsigned long>(sample.collectionUs));
}

template<class Sink>
bool tryWrite(Sink& sink, const char* line, size_t length) {
  const int available = sink.availableForWrite();
  return available >= 0 && static_cast<size_t>(available) >= length &&
         sink.write(line, length) == length;
}
}
