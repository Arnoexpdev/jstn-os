#pragma once

#include <stdint.h>

namespace power {
enum class QuiesceResult { waiting, ready, timedOut };

class Quiesce {
 public:
  static constexpr uint32_t limitMs = 15000;

  QuiesceResult check(uint32_t now, bool idle) {
    if (!started_) {
      started_ = true;
      since_ = now;
    }
    if (!idle && now - since_ < limitMs) return QuiesceResult::waiting;
    reset();
    return idle ? QuiesceResult::ready : QuiesceResult::timedOut;
  }

  void reset() { started_ = false; }

 private:
  bool started_ = false;
  uint32_t since_ = 0;
};
}
