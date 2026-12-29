#include <cassert>
#include <limits>
#include <string>
#include <vector>

#include "diagnostics/log.h"

namespace {
std::vector<std::string> written;
size_t attempts = 0;
bool accepting = true;

bool sink(const char* line, size_t size) {
  ++attempts;
  if (!accepting) return false;
  written.emplace_back(line, size);
  return true;
}
}  // namespace

int main() {
  using diagnostics::Event;
  using diagnostics::Level;
  using diagnostics::Log;

  Log log;
  log.record(0, Event::keyboardActivity, 1);
  log.drain(0, sink);
  assert(attempts == 0);
  for (size_t i = 0; i < Log::capacity + 2; ++i) {
    log.record(i, Event::boot, static_cast<int32_t>(i));
  }
  assert(log.highWater() == Log::capacity);
  assert(log.dropped() == 2);

  accepting = false;
  log.drain(0, sink);
  log.drain(Log::intervalMs - 1, sink);
  assert(attempts == 1);
  assert(written.empty());

  accepting = true;
  for (size_t i = 0; i < Log::capacity; ++i) {
    const auto now = (i + 1) * Log::intervalMs;
    log.drain(now, sink);
    log.drain(now, sink);
    assert(written.size() == i + 1);
    const auto record = "log uptime_ms=" + std::to_string(i) +
                        " level=INFO component=system event=boot detail=" +
                        std::to_string(i) + " dropped=2 queue_peak=16\n";
    assert(written.back() == record);
  }
  log.drain(1000, sink);
  assert(written.size() == Log::capacity);

  // After head wraparound, new records retain their order and old entries
  // never reappear. These timestamps also exceed the 32-bit millis() range.
  const uint64_t afterWrap = uint64_t{1} << 32;
  log.record(afterWrap, Event::routeChanged, 1);
  log.record(afterWrap + 1, Event::contactWriteFailed,
             std::numeric_limits<int32_t>::min());
  log.drain(afterWrap, sink);
  log.drain(afterWrap + Log::intervalMs, sink);
  assert(written[Log::capacity].find("uptime_ms=4294967296 level=INFO component=shell event=route") !=
         std::string::npos);
  assert(written.back().find("level=WARN component=storage event=contact_write_failed detail=-2147483648") !=
         std::string::npos);

  Log debug{Level::debug};
  debug.record(5, Event::keyboardActivity, 1);
  debug.drain(5, sink);
  assert(written.back() ==
         "log uptime_ms=5 level=DEBUG component=input event=key_activity detail=1 dropped=0 queue_peak=1\n");
}
