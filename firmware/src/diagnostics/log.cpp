#include "log.h"

#include <cinttypes>
#include <cstdio>
#include <limits>

namespace {

using diagnostics::Event;
using diagnostics::Level;

struct Description {
  Level level;
  const char* component;
  const char* event;
};

constexpr Description kEvents[] = {
    {Level::info, "system", "boot"},
    {Level::info, "shell", "route"},
    {Level::debug, "input", "key_activity"},
    {Level::info, "cellular", "modem_state"},
    {Level::info, "power", "sleep_requested"},
    {Level::info, "power", "wake_result"},
    {Level::info, "power", "shutdown_requested"},
    {Level::info, "storage", "contact_write"},
    {Level::warning, "storage", "contact_write_failed"},
    {Level::warning, "system", "crash_recovered"},
};

const Description& describe(Event event) {
  return kEvents[static_cast<size_t>(event)];
}

constexpr const char* kLevels[] = {"DEBUG", "INFO", "WARN"};

}  // namespace

namespace diagnostics {

void Log::record(uint64_t uptimeMs, Event event, int32_t detail) {
  if (describe(event).level < minimum_) return;
  if (count_ == capacity) {
    if (dropped_ < std::numeric_limits<uint32_t>::max()) ++dropped_;
    return;
  }
  entries_[(head_ + count_) % capacity] = {uptimeMs, detail, event};
  ++count_;
  if (count_ > highWater_) highWater_ = count_;
}

void Log::drain(uint64_t uptimeMs, Sink sink) {
  if (count_ == 0 || uptimeMs < nextDrainMs_) return;
  nextDrainMs_ = uptimeMs + intervalMs;

  const Entry& entry = entries_[head_];
  const auto& description = describe(entry.event);
  char line[144];
  const int length = std::snprintf(
      line, sizeof(line),
      "log uptime_ms=%" PRIu64 " level=%s component=%s event=%s"
      " detail=%" PRId32 " dropped=%" PRIu32 " queue_peak=%u\n",
      entry.uptimeMs, kLevels[static_cast<size_t>(description.level)],
      description.component, description.event, entry.detail, dropped_,
      static_cast<unsigned>(highWater_));
  if (length <= 0 || static_cast<size_t>(length) >= sizeof(line)) return;
  if (sink(line, static_cast<size_t>(length))) {
    head_ = (head_ + 1) % capacity;
    --count_;
  }
}

}  // namespace diagnostics
