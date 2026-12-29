#pragma once

#include <stddef.h>
#include <stdint.h>

namespace cellular {
constexpr size_t phoneNumberCapacity = 21;
constexpr size_t phoneDraftCapacity = 161;

enum class PhoneAction { none, dial, answer, reject, hangup };
enum class PhoneOverlay { none, ringing, dialing, active, held, missed, failed };

struct PhoneDraft {
  char number[phoneNumberCapacity]{};
  char text[phoneDraftCapacity]{};
  uint32_t generation = 0;
  bool interrupted = false;
};

bool validPhoneNumber(const char* number);

class PhoneState {
 public:
  void interrupt(uint32_t generation);
  bool resume(uint32_t generation);
  PhoneOverlay overlay() const { return overlay_; }
  bool controlsCall() const {
    return overlay_ == PhoneOverlay::ringing || overlay_ == PhoneOverlay::dialing ||
           overlay_ == PhoneOverlay::active || overlay_ == PhoneOverlay::held;
  }
  void setDialing() { show(PhoneOverlay::dialing); }
  const char* peer() const { return peer_; }
  bool withheld() const { return withheld_; }
  void updatePeer(const char* number, bool withheld);
  uint32_t revision() const { return revision_; }
  // Touch belongs to the controls actually painted on the e-paper panel.
  // The shade and Power menu share the same frame/press barrier as calls.
  void invalidateControls() { ++epoch_; }
  uint32_t controlsEpoch() const { return epoch_; }
  uint32_t displayedEpoch() const { return displayed_; }
  void presented(uint32_t epoch) { if (epoch == epoch_) displayed_ = epoch; }
  bool touchReady() const { return displayed_ == epoch_ && waiting_ == PhoneAction::none; }
  PhoneAction waiting() const { return waiting_; }
  void submitted(PhoneAction action, uint32_t now);
  bool commandExpired(uint32_t now) const;
  void clearCommand();
  uint32_t missed() const { return missed_; }
  void clearMissed();
  bool request(PhoneAction action, uint32_t generation);
  PhoneAction take(uint32_t generation);
  void setRing();
  void setActive();
  void setHeld();
  void setEnded(bool missed);
  void setFailed();
  const PhoneDraft& draft() const { return draft_; }
  PhoneDraft& draft() { return draft_; }

 private:
  void show(PhoneOverlay overlay);
  PhoneDraft draft_{};
  char peer_[phoneNumberCapacity]{};
  bool withheld_ = false;
  uint32_t revision_ = 0;
  uint32_t epoch_ = 0;
  uint32_t displayed_ = 0;
  uint32_t submittedAt_ = 0;
  PhoneAction waiting_ = PhoneAction::none;
  PhoneOverlay overlay_ = PhoneOverlay::none;
  PhoneAction pending_ = PhoneAction::none;
  uint32_t actionGeneration_ = 0;
  uint32_t missed_ = 0;
};
}
