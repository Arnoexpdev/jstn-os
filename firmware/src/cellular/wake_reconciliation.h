#pragma once

#include <stdint.h>

namespace cellular {
class StandbyPollSchedule {
 public:
  static constexpr uint32_t callIntervalMs = 2000;
  static constexpr uint32_t inboxIntervalMs = 30000;

  void start(uint32_t now) {
    lastCall_ = now - callIntervalMs;
    lastInbox_ = now;
  }

  bool callDue(uint32_t now) {
    if (now - lastCall_ < callIntervalMs) return false;
    lastCall_ = now;
    return true;
  }

  bool inboxDue(uint32_t now) {
    if (now - lastInbox_ < inboxIntervalMs) return false;
    lastInbox_ = now;
    return true;
  }

 private:
  uint32_t lastCall_ = 0;
  uint32_t lastInbox_ = 0;
};

struct WakeReconState {
  uint32_t unread = 0;
  uint32_t inboxRevision = 0;
  uint32_t riEdges = 0;
  uint32_t keyEvents = 0;
  bool callActive = false;
  bool userInput = false;
  bool storageBusy = false;
  bool storageError = false;
  bool wakePending = false;
};

enum class ReconcileResult { idle, inboxPending, resleepBlocked, storageError };

ReconcileResult reconcileWake(WakeReconState& state, uint32_t riEdges,
                              uint32_t keyEvents, uint32_t inboxRevision);
bool permitResleep(const WakeReconState& state);
}
