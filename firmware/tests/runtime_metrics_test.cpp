#include "diagnostics/runtime_metrics.h"

#include <cassert>
#include <cstring>
#include <limits>

int main() {
  using diagnostics::Timing;
  using diagnostics::TimingStats;
  using diagnostics::elapsed32;

  static_assert(elapsed32(9, std::numeric_limits<uint32_t>::max() - 10) == 20,
                "Elapsed time must survive a microsecond counter wrap");
  TimingStats stats;
  char line[220];
  diagnostics::formatTiming(line, sizeof(line), 41, Timing::touchRead, stats);
  assert(std::strcmp(line, "perf t_ms=41 metric=touch_read n=0 us=na\n") == 0);
  stats.record(100);
  stats.record(101);
  stats.record(20000);
  stats.record(3000000);
  stats.record(3000001);
  assert(stats.count == 5 && stats.maxUs == 3000001 && stats.lastUs == 3000001);
  diagnostics::formatTiming(line, sizeof(line), 4294967296ULL, Timing::inputFrame, stats);
  assert(std::strcmp(line, "perf t_ms=4294967296 metric=input_frame n=5 last_us=3000001"
                           " max_us=3000001 buckets=1,1,0,1,0,0,0,1,1\n") == 0);
  stats.count = std::numeric_limits<uint32_t>::max();
  stats.record(40);
  assert(stats.count == std::numeric_limits<uint32_t>::max() && stats.buckets[0] == 1);
}
