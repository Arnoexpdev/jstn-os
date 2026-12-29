#pragma once

#include "../os/hal/storage_capacity.h"

namespace shell {
struct StatisticsSnapshot {
  size_t heapFreeBytes = 0;
  size_t heapTotalBytes = 0;
  storage::Capacity nvs;
  size_t psramFreeBytes = 0;
  size_t psramTotalBytes = 0;
};

struct StatisticsLines {
  char heap[64];
  char nvs[64];
  char psram[64];
};

StatisticsLines formatStatistics(const StatisticsSnapshot& snapshot);
}
