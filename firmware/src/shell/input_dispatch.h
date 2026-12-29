#pragma once

#include <cstddef>
#include <cstdint>

namespace shell {

enum class InputType : uint8_t { key, touch };

enum class PushOutcome : uint8_t { queued, coalesced, dropped };

enum class DrainControl : uint8_t { next, stop };

struct InputEvent {
  uint64_t timestampMs = 0;
  uint32_t callEpoch = 0;
  uint32_t readStartUs = 0;
  InputType type = InputType::key;
  int16_t x = 0;
  int16_t y = 0;
  uint8_t code = 0;
  char value = 0;
  bool active = false;
  bool firstTouch = false;
};

struct DispatchCounters {
  uint32_t enqueued = 0;
  uint32_t dispatched = 0;
  uint32_t coalesced = 0;
  uint32_t dropped = 0;
  uint32_t expired = 0;
  uint32_t resyncs = 0;
  size_t highWater = 0;
};

// Cooperative single-owner bounded input dispatcher.
// - Capacity is fixed at 16 events (no heap allocation).
// - Consecutive active touch moves at the queue tail coalesce in-place while
//   preserving press and release edges.
// - Queue saturation or deadline expiry sets a per-source resync flag so the
//   consumer can clear held key/touch state and avoid stuck presses.
class InputDispatcher {
 public:
  static constexpr size_t capacity = 16;
  static constexpr size_t maxDrainPerTick = 8;
  static constexpr uint64_t defaultDeadlineMs = 2000;
  static constexpr uint8_t resyncKey = 0x01;
  static constexpr uint8_t resyncTouch = 0x02;

  using Handler = DrainControl (*)(const InputEvent& event, void* context);

  explicit InputDispatcher(uint64_t deadlineMs = defaultDeadlineMs)
      : deadlineMs_(deadlineMs) {}

  PushOutcome pushKey(uint64_t nowMs, uint8_t code, char value, bool pressed,
                      uint32_t readStartUs = 0, uint32_t callEpoch = 0);
  PushOutcome pushTouch(uint64_t nowMs, int16_t x, int16_t y, bool active,
                        uint32_t readStartUs = 0, uint32_t displayedEpoch = 0);

  size_t drain(uint64_t nowMs, size_t maxItems, Handler handler, void* context);
  bool touchLost() const { return (pendingResync_ & resyncTouch) != 0; }
  uint8_t consumeResync();

  size_t size() const { return count_; }
  bool empty() const { return count_ == 0; }
  const DispatchCounters& counters() const { return counters_; }
  void reset();

 private:
  void markResync(uint8_t flag);
  PushOutcome enqueue(const InputEvent& event, uint8_t resyncFlag);

  InputEvent entries_[capacity]{};
  DispatchCounters counters_{};
  uint64_t deadlineMs_;
  size_t head_ = 0;
  size_t count_ = 0;
  uint8_t pendingResync_ = 0;
  bool lastTouchActive_ = false;
};

}  // namespace shell
