#include "call_state.h"

#include <cstring>

namespace cellular {
bool CallStateService::finish(uint64_t unixSeconds, CallOutcome outcome) {
  if (!hasActive_) return false;
  active_.unixEnd = unixSeconds;
  active_.durationSeconds = active_.unixStart != 0 && unixSeconds >= active_.unixStart
                                ? static_cast<uint32_t>(unixSeconds - active_.unixStart)
                                : 0;
  active_.outcome = outcome;
  if (!validCall(active_) && active_.address[0] == '\0') {
    active_.address[0] = '\0';
  }
  completed_ = active_;
  completeAvailable_ = true;
  hasActive_ = false;
  state_ = outcome == CallOutcome::failed ? CallState::failed : CallState::ending;
  return true;
}

bool CallStateService::observe(VoiceObservation observation, uint64_t unixSeconds,
                               const char* address) {
  completeAvailable_ = false;
  using cellular::VoiceEvent;
  // This UI controls one call. Never re-arm answer or borrow another row's
  // identity on a repeated RING, call waiting, or an unrelated CLCC row.
  if (observation.event == VoiceEvent::waiting) return false;
  if (!hasActive_) index_ = 0;
  if (observation.index && hasActive_ &&
      ((index_ && index_ != observation.index) ||
       observation.incoming != (active_.direction == CallDirection::incoming))) return false;
  if (observation.event == VoiceEvent::ring || observation.event == VoiceEvent::incoming) {
    if (hasActive_ && state_ != CallState::ringing) return false;
    if (!hasActive_) {
      active_ = {};
      active_.direction = CallDirection::incoming;
      active_.unixStart = unixSeconds;
      active_.outcome = CallOutcome::missed;
      if (address) std::strncpy(active_.address, address, callAddressCapacity - 1);
      hasActive_ = true;
    }
    if (observation.index) index_ = observation.index;
    state_ = CallState::ringing;
    return true;
  }
  if (observation.event == VoiceEvent::dialing || observation.event == VoiceEvent::alerting) {
    if (hasActive_ && state_ != CallState::dialing && state_ != CallState::alerting) return false;
    if (!hasActive_) {
      active_ = {};
      active_.direction = CallDirection::outgoing;
      active_.unixStart = unixSeconds;
      active_.outcome = CallOutcome::unknown;
      if (address) std::strncpy(active_.address, address, callAddressCapacity - 1);
      hasActive_ = true;
    }
    if (observation.index) index_ = observation.index;
    state_ = observation.event == VoiceEvent::dialing ? CallState::dialing : CallState::alerting;
    return true;
  }
  if (observation.event == VoiceEvent::active || observation.event == VoiceEvent::held) {
    if (!hasActive_) {
      active_ = {};
      active_.direction = observation.incoming ? CallDirection::incoming : CallDirection::outgoing;
      active_.unixStart = unixSeconds;
      active_.outcome = CallOutcome::unknown;
      hasActive_ = true;
    }
    if (observation.index) index_ = observation.index;
    state_ = observation.event == VoiceEvent::active ? CallState::active : CallState::held;
    return true;
  }
  if (observation.event == VoiceEvent::ended) {
    const CallOutcome outcome = state_ == CallState::ringing ? CallOutcome::missed : CallOutcome::completed;
    const bool completed = finish(unixSeconds, outcome);
    if (completed) state_ = CallState::ending;
    else state_ = CallState::idle;
    return completed;
  }
  if (observation.event == VoiceEvent::busy) return finish(unixSeconds, CallOutcome::busy);
  if (observation.event == VoiceEvent::noAnswer) return finish(unixSeconds, CallOutcome::noAnswer);
  if (observation.event == VoiceEvent::noDialTone) return finish(unixSeconds, CallOutcome::failed);
  return false;
}

bool CallStateService::observeRestart() {
  completeAvailable_ = false;
  if (state_ == CallState::idle) return false;
  state_ = CallState::idle;
  hasActive_ = false;
  active_ = {};
  return true;
}
}
