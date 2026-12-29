#pragma once

#include <stdint.h>

namespace cellular {
class Reconnect {
 public:
  void request(bool enabled) {
    wanted_ = enabled;
    if (!enabled) clear();
  }

  void registered() { clear(); }

  void failed(uint32_t now) {
    if (!wanted_ || waiting_) return;
    waiting_ = true;
    deadline_ = now + delay_;
    if (delay_ < 60000) delay_ = delay_ > 30000 ? 60000 : delay_ * 2;
  }

  bool takeStart(uint32_t now) {
    if (!wanted_ || (waiting_ && static_cast<int32_t>(now - deadline_) < 0)) return false;
    waiting_ = false;
    return true;
  }

  bool wanted() const { return wanted_; }
  bool waiting() const { return waiting_; }

 private:
  void clear() {
    waiting_ = false;
    delay_ = 2000;
  }

  bool wanted_ = false;
  bool waiting_ = false;
  uint32_t deadline_ = 0;
  uint32_t delay_ = 2000;
};
}
