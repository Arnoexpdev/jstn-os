#pragma once

#include <cstddef>
#include <cstdint>

namespace diagnostics {

enum class Level : uint8_t { debug, info, warning };
enum class Event : uint8_t {
  boot, routeChanged, keyboardActivity, modemChanged, sleepRequested,
  wakeResult, shutdownRequested, contactWrite, contactWriteFailed,
  crashRecovered
};

// One cooperative owner calls record() and drain() in task context.
// The sink returns true only when it can accept the full formatted record.
class Log {
 public:
  static constexpr size_t capacity = 16;
  static constexpr uint64_t intervalMs = 50;
  using Sink = bool (*)(const char*, size_t);

  explicit Log(Level minimum = Level::info) : minimum_(minimum) {}
  void record(uint64_t uptimeMs, Event event, int32_t detail = 0);
  void drain(uint64_t uptimeMs, Sink sink);

  uint32_t dropped() const { return dropped_; }
  size_t highWater() const { return highWater_; }

 private:
  struct Entry {
    uint64_t uptimeMs;
    int32_t detail;
    Event event;
  };

  Entry entries_[capacity]{};
  uint64_t nextDrainMs_ = 0;
  uint32_t dropped_ = 0;
  size_t head_ = 0;
  size_t count_ = 0;
  size_t highWater_ = 0;
  Level minimum_;
};

}  // namespace diagnostics
