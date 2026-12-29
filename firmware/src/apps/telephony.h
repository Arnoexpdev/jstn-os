#pragma once
#include "../shell/shell.h"
#include "../cellular/call_state.h"
#include "../cellular/modem_clock.h"
#include "../messages/sms_service.h"
#include "../os/hal/files.h"

namespace apps {
inline bool messagesAllowed(const shell::State& state, bool storageReady) {
  return state.preferences.cellularEnabled && storageReady && state.preferences.saved.cellularMessages &&
         state.historyResult != messages::LoadResult::error;
}

struct Registration {
  bool sms;
  bool open;
};

class RegistrationPolicy {
 public:
  Registration evaluate(shell::State& state, uint64_t now, bool terminal,
                        bool enabled, bool keepRegistered, bool voice) {
    if (!state.preferences.cellularEnabled) {
      automaticWasOn = state.timeWaiting = false;
      return {false, false};
    }
    const bool awake = state.powerAction == shell::PowerAction::none && !terminal;
    const bool sms = keepRegistered || (awake && enabled);
    if (state.automaticTime && !automaticWasOn) started = now;
    automaticWasOn = state.automaticTime;
    state.timeWaiting = state.automaticTime && (!state.clock.fromNetwork || state.retryNetworkTime) &&
                        now - started < 60000;
    const bool diagnostics = state.page == shell::Page::cellular;
    const bool phone = voice && (state.phone.controlsCall() ||
                                 (awake && state.page == shell::Page::phone));
    return {sms, sms || (awake && (state.timeWaiting || diagnostics || state.internet.dataOn)) || phone};
  }

 private:
  bool automaticWasOn = false;
  uint64_t started = 0;
};

template<class Clock>
void observeNetworkTime(shell::State& state, const cellular::ModemClock& utc, Clock clock) {
  if (!state.preferences.cellularEnabled || !state.automaticTime || utc.year < 2000 || utc.year > 2099 ||
      utc.month > 12 || utc.day > 31) return;
  const clocksvc::Date date{uint16_t(utc.year), uint8_t(utc.month), uint8_t(utc.day)};
  if (clocksvc::setNetworkTime(state.clock, date, utc.secondsOfDay, utc.offsetMinutes, clock()))
    state.retryNetworkTime = state.timeWaiting = false;
}

// Compare against the snapshot taken before input and modem polling.
// Only outcome changes require reloading the durable history.
template<class Native, class Sent, class Received>
void reconcileSms(unsigned previousSmsReceived, Sent previousSmsSendResult,
                  Received previousSmsReceiveResult, bool& changed) {
  static unsigned reportedSmsNotices = 0;
  static unsigned reportedInboxChecks = 0;
  if (reportedSmsNotices != Native::smsService().notifications() ||
      reportedInboxChecks != Native::smsService().inboxChecks() ||
      previousSmsReceived != Native::smsService().received() ||
      previousSmsSendResult != Native::smsService().sendResult() ||
      previousSmsReceiveResult != Native::smsService().receiveResult()) {
    reportedSmsNotices = Native::smsService().notifications();
    reportedInboxChecks = Native::smsService().inboxChecks();
    Native::serial().printf("sms progress notices=%u scans=%u records=%u decoded=%u saved=%u duplicates=%u receive=%u send=%u\n",
                  reportedSmsNotices, reportedInboxChecks, Native::smsService().inboxRecords(),
                  Native::smsService().decoded(), Native::smsService().received(), Native::smsService().duplicates(),
                  static_cast<unsigned>(Native::smsService().receiveResult()),
                  static_cast<unsigned>(Native::smsService().sendResult()));
  }
  if (previousSmsReceived != Native::smsService().received() ||
      previousSmsSendResult != Native::smsService().sendResult() ||
      previousSmsReceiveResult != Native::smsService().receiveResult()) {
    const auto refresh = Native::refreshSmsHistory(true);
    if (refresh != records::Status::ok) {
#ifdef ATLAS_STANDBY_TRIAL
      Native::resleepAfterSms() = false;
#endif
      Native::serial().printf("sms history refresh failed status=%d\n", static_cast<int>(refresh));
    }
    changed = Native::state().selection == shell::messagesApp ||
              Native::state().page == shell::Page::conversation ||
              Native::state().page == shell::Page::composeMessage || changed;
  }
}

struct OfflineSms {
  bool ready() const { return false; }
  bool requestSend(const char*, const char*) { return false; }
  messages::SendResult sendResult() const { return messages::SendResult::idle; }
};

// Timestamp zero preserves the current call-history behavior (D05).
template<class Accepted, class Report, class Save, class Watch>
void observeVoice(shell::State& state, cellular::CallStateService& calls,
                  cellular::VoiceObservation observation, const char* number,
                  Accepted accepted, Report report, Save save, Watch watch) {
  const auto previous = calls.state();
  // CLIP is unindexed. Only the current incoming ring can own it. Indexed
  // CLCC rows can still supply the peer after pickup. Keep it out of history.
  if (observation.event == cellular::VoiceEvent::callerId) {
    if (previous == cellular::CallState::ringing)
      state.phone.updatePeer(observation.number, observation.withheld);
    return;
  }
  if (!calls.observe(observation, 0, number)) return;
  accepted();
  if (calls.state() != previous) {
    state.phoneFeedback = nullptr;
    report(calls.state());
  }
  using cellular::CallState;
  switch (calls.state()) {
    case CallState::ringing: state.phone.setRing(); break;
    case CallState::dialing:
    case CallState::alerting: state.phone.setDialing(); break;
    case CallState::active: state.phone.setActive(); break;
    case CallState::held: state.phone.setHeld(); break;
    case CallState::failed:
    case CallState::ending:
      if (calls.completed().outcome == cellular::CallOutcome::failed) state.phone.setFailed();
      else state.phone.setEnded(calls.completed().outcome == cellular::CallOutcome::missed &&
                                state.phone.waiting() != cellular::PhoneAction::reject);
      save(calls.completed());
      break;
    case CallState::idle: break;
  }
  if (state.phone.controlsCall()) {
    state.shade.open = false;
    state.phone.updatePeer(number ? number : observation.number, observation.withheld);
  }
  watch(state.phone.controlsCall());
}

// Submit before polling so a synchronous observation can update the overlay
// and feedback during the same tick. Each port is called exactly once.
template<class Submit, class Poll, class Snapshot, class Report>
bool pollTelephony(shell::State& state, Registration request, uint32_t now,
                   Submit submit, Poll poll, Snapshot snapshot, Report report) {
  const auto revision = state.phone.revision();
  const auto* feedback = state.phoneFeedback;
  const auto action = submit(state, now);
  if (poll(request, now) || state.phone.commandExpired(now)) {
    state.phone.clearCommand();
    state.phoneFeedback = "Call command failed";
  }
  const bool voiceChanged = action != cellular::PhoneAction::none ||
      revision != state.phone.revision() || feedback != state.phoneFeedback;
  const auto& cell = snapshot();
  const auto previous = state.cellular;
  const bool linkChanged = cell.modem != previous.modem || cell.network != previous.network;
  if (!linkChanged && cell.sim == previous.sim && cell.rssi == previous.rssi) return voiceChanged;
  state.cellular = cell;
  report(cell, linkChanged);
  return voiceChanged || state.shade.open || state.page == shell::Page::cellular ||
         state.page == shell::Page::cellularSettings || state.page == shell::Page::statistics;
}
}
