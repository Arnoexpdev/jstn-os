#pragma once

#include <stdint.h>

namespace keyboard {
class HeldKeys {
 public:
  // Matrix codes are one-based. Callers validate the code before updating it.
  bool update(uint8_t code, bool pressed) {
    const uint64_t bit = uint64_t{1} << (code - 1);
    const bool wasPressed = (held_ & bit) != 0;
    if (pressed) held_ |= bit;
    else held_ &= ~bit;
    return pressed && !wasPressed;
  }

 private:
  uint64_t held_ = 0;
};

class WakeSequence {
 public:
  static constexpr uint32_t timeoutMs = 4000;

  bool press(char key, uint32_t nowMs) {
    const bool complete = waitingForSpace_ && key == ' ' && nowMs - enterMs_ < timeoutMs;
    waitingForSpace_ = key == '\n';
    if (waitingForSpace_) enterMs_ = nowMs;
    return complete;
  }

 private:
  bool waitingForSpace_ = false;
  uint32_t enterMs_ = 0;
};

struct Event {
  uint8_t code;
  char characterHint;
  char value;
  bool pressed;
};

}
