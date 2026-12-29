#pragma once

#include "call_codec.h"
#include "bench_observation.h"

namespace cellular {
enum class CallState { idle, ringing, dialing, alerting, active, held, ending, failed };

class CallStateService {
 public:
  CallState state() const { return state_; }
  bool completeAvailable() const { return completeAvailable_; }
  const CallRecord& completed() const { return completed_; }
  bool observe(VoiceObservation observation, uint64_t unixSeconds, const char* address);
  bool observeRestart();

 private:
  bool finish(uint64_t unixSeconds, CallOutcome outcome);
  CallState state_ = CallState::idle;
  CallRecord completed_{};
  CallRecord active_{};
  bool completeAvailable_ = false;
  bool hasActive_ = false;
  uint8_t index_ = 0;
};
}
