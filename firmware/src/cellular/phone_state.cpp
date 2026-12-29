#include "phone_state.h"

#include <cctype>
#include <cstring>

namespace cellular {
bool validPhoneNumber(const char* number) {
  if (!number || number[0] == '\0') return false;
  size_t length = std::strlen(number);
  if (length >= phoneNumberCapacity) return false;
  bool digit = false;
  for (size_t i = 0; i < length; ++i) {
    unsigned char byte = static_cast<unsigned char>(number[i]);
    if (std::isdigit(byte)) {
      digit = true;
    } else if (number[i] != '+' && number[i] != '-' && number[i] != ' ') {
      return false;
    }
  }
  return digit;
}

void PhoneState::interrupt(uint32_t generation) {
  draft_.generation = generation;
  draft_.interrupted = true;
}

bool PhoneState::resume(uint32_t generation) {
  if (!draft_.interrupted || draft_.generation != generation) return false;
  draft_.interrupted = false;
  return true;
}

void PhoneState::clearMissed() { missed_ = 0; }

bool PhoneState::request(PhoneAction action, uint32_t generation) {
  if (pending_ != PhoneAction::none || waiting_ != PhoneAction::none) return false;
  if (action == PhoneAction::none) return false;
  if (action == PhoneAction::dial && (controlsCall() || !validPhoneNumber(draft_.number))) return false;
  if ((action == PhoneAction::answer || action == PhoneAction::reject) &&
      overlay_ != PhoneOverlay::ringing) return false;
  if (action == PhoneAction::hangup && (!controlsCall() || overlay_ == PhoneOverlay::ringing)) return false;
  pending_ = action;
  actionGeneration_ = generation;
  return true;
}

PhoneAction PhoneState::take(uint32_t generation) {
  const auto action = actionGeneration_ == generation ? pending_ : PhoneAction::none;
  pending_ = PhoneAction::none;
  actionGeneration_ = 0;
  return action;
}

void PhoneState::updatePeer(const char* number, bool withheld) {
  if (!controlsCall() || withheld_) return;
  if (withheld) {
    withheld_ = true;
    std::memset(peer_, 0, sizeof(peer_));
  } else {
    if (!validPhoneNumber(number) || !std::strcmp(peer_, number)) return;
    std::strcpy(peer_, number);
  }
  ++revision_;
}

void PhoneState::submitted(PhoneAction action, uint32_t now) {
  if (action == PhoneAction::none || action == PhoneAction::dial) return;
  waiting_ = action;
  submittedAt_ = now;
  ++epoch_;
  ++revision_;
}

bool PhoneState::commandExpired(uint32_t now) const {
  // An OK without a call-state change must eventually allow another attempt.
  return waiting_ != PhoneAction::none && now - submittedAt_ >= 12000;
}

void PhoneState::clearCommand() {
  if (waiting_ == PhoneAction::none) return;
  waiting_ = PhoneAction::none;
  ++epoch_;
  ++revision_;
}

void PhoneState::show(PhoneOverlay overlay) {
  if (overlay_ == overlay) return;
  overlay_ = overlay;
  pending_ = PhoneAction::none;
  if (!controlsCall()) {
    std::memset(peer_, 0, sizeof(peer_));
    withheld_ = false;
    waiting_ = PhoneAction::none;
  } else if (waiting_ == PhoneAction::answer || waiting_ == PhoneAction::reject) {
    waiting_ = PhoneAction::none;
  }
  ++epoch_;
  ++revision_;
}

void PhoneState::setRing() {
  if (!controlsCall()) show(PhoneOverlay::ringing);
}
void PhoneState::setActive() { show(PhoneOverlay::active); }
void PhoneState::setHeld() { show(PhoneOverlay::held); }
void PhoneState::setEnded(bool missedCall) {
  show(missedCall ? PhoneOverlay::missed : PhoneOverlay::none);
  if (missedCall) ++missed_;
}
void PhoneState::setFailed() { show(PhoneOverlay::failed); }
}
