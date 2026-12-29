#include "input_dispatch.h"

namespace shell {

void InputDispatcher::markResync(uint8_t flag) {
  if ((pendingResync_ & flag) == 0) {
    pendingResync_ |= flag;
    ++counters_.resyncs;
  }
}

PushOutcome InputDispatcher::enqueue(const InputEvent& event, uint8_t resyncFlag) {
  if (count_ >= capacity) {
    ++counters_.dropped;
    markResync(resyncFlag);
    return PushOutcome::dropped;
  }
  const size_t tail = (head_ + count_) % capacity;
  entries_[tail] = event;
  ++count_;
  ++counters_.enqueued;
  if (count_ > counters_.highWater) {
    counters_.highWater = count_;
  }
  return PushOutcome::queued;
}

PushOutcome InputDispatcher::pushKey(uint64_t nowMs, uint8_t code, char value,
                                     bool pressed, uint32_t readStartUs, uint32_t callEpoch) {
  InputEvent event;
  event.callEpoch = callEpoch;
  event.timestampMs = nowMs;
  event.readStartUs = readStartUs;
  event.type = InputType::key;
  event.code = code;
  event.value = value;
  event.active = pressed;
  return enqueue(event, resyncKey);
}

PushOutcome InputDispatcher::pushTouch(uint64_t nowMs, int16_t x, int16_t y,
                                       bool active, uint32_t readStartUs, uint32_t displayedEpoch) {
  const bool isMove = active && lastTouchActive_;
  lastTouchActive_ = active;

  if (isMove && count_ > 0) {
    InputEvent& tail = entries_[(head_ + count_ - 1) % capacity];
    if (tail.type == InputType::touch && tail.active && tail.callEpoch == displayedEpoch &&
        // A swipe needs its original press even on the first Home frame (epoch zero).
        !tail.firstTouch) {
      tail.timestampMs = nowMs;
      tail.readStartUs = readStartUs;
      tail.x = x;
      tail.y = y;
      ++counters_.coalesced;
      return PushOutcome::coalesced;
    }
  }

  InputEvent event;
  event.callEpoch = displayedEpoch;
  event.firstTouch = active && !isMove;
  event.timestampMs = nowMs;
  event.readStartUs = readStartUs;
  event.type = InputType::touch;
  event.x = x;
  event.y = y;
  event.active = active;
  return enqueue(event, resyncTouch);
}

size_t InputDispatcher::drain(uint64_t nowMs, size_t maxItems, Handler handler,
                              void* context) {
  size_t delivered = 0;
  while (count_ > 0 && delivered < maxItems) {
    const InputEvent event = entries_[head_];
    head_ = (head_ + 1) % capacity;
    --count_;

    if (nowMs >= event.timestampMs && (nowMs - event.timestampMs) > deadlineMs_) {
      ++counters_.expired;
      markResync(event.type == InputType::key ? resyncKey : resyncTouch);
      continue;
    }

    ++counters_.dispatched;
    ++delivered;
    if (handler != nullptr && handler(event, context) == DrainControl::stop) {
      break;
    }
  }
  return delivered;
}

uint8_t InputDispatcher::consumeResync() {
  const uint8_t flags = pendingResync_;
  pendingResync_ = 0;
  return flags;
}

void InputDispatcher::reset() {
  head_ = 0;
  count_ = 0;
  pendingResync_ = 0;
  lastTouchActive_ = false;
  counters_ = {};
}

}  // namespace shell
