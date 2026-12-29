#include "statistics.h"

#include <cstdio>

namespace {
void formatCapacity(char (&text)[64], size_t free, size_t total, const char* units) {
  if (total == 0 || free > total) {
    std::snprintf(text, sizeof(text), "Unavailable");
    return;
  }
  std::snprintf(text, sizeof(text), "%zu / %zu %s free", free, total, units);
}
}

namespace shell {
StatisticsLines formatStatistics(const StatisticsSnapshot& snapshot) {
  StatisticsLines lines{};
  formatCapacity(lines.heap, snapshot.heapFreeBytes, snapshot.heapTotalBytes, "bytes");
  formatCapacity(lines.nvs, snapshot.nvs.freeEntries, snapshot.nvs.totalEntries, "entries");
  formatCapacity(lines.psram, snapshot.psramFreeBytes, snapshot.psramTotalBytes, "B");
  return lines;
}
}
