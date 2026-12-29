#pragma once
#include "../power/gauge.h"
#include "../cellular/wake_reconciliation.h"
#include "../power/suspend.h"
#include "../shell/render_worker.h"

namespace runtime {
// Always sample calls before polling the one modem owner. Only saved
// deliveries wake the shell. Busy work keeps the native loop running.
template<class Modem>
power::SleepActivity serviceStandby(cellular::StandbyPollSchedule& schedule,
                                    uint32_t now, unsigned receivedAtSleep) {
  if (schedule.callDue(now)) Modem::checkCalls();
  if (Modem::inboxAvailable() && !Modem::busy() && schedule.inboxDue(now)) {
    Modem::checkInbox(now);
  }
  Modem::poll(now);
  if (Modem::callActive() || Modem::received() != receivedAtSleep) {
    return power::SleepActivity::wake;
  }
  return Modem::busy() ? power::SleepActivity::busy : power::SleepActivity::idle;
}

struct Terminal {
  uint32_t& id;
  uint32_t& submittedUs;
  shell::PowerAction& action;
};

template<class Port>
void executePowerAction(shell::State& state) {
  const shell::PowerAction action = state.powerAction;
  state.powerAction = shell::PowerAction::none;
  state.powerMessage = nullptr;
  Port::refreshBattery();
  if (action == shell::PowerAction::sleep) {
    if (state.battery.supply != power::Supply::battery || !state.keyboardAvailable) {
      state.page = shell::Page::power;
      state.powerMessage = state.battery.supply == power::Supply::external
                               ? "Unplug USB to sleep" : "Sleep needs battery and keypad";
      Port::log(state.powerMessage);
      return;
    }
    if (!Port::turnOff()) {
      Port::restoreRadios();
      state.powerMessage = "Could not turn off radios";
      return;
    }
    Port::observeRadios();
    state.page = shell::Page::sleeping;
  } else if (state.battery.supply != power::Supply::battery) {
    state.page = shell::Page::power;
    state.powerMessage = state.battery.supply == power::Supply::external
                             ? "Unplug USB to shut down" : "Battery supply unavailable";
    Port::log(state.powerMessage);
    return;
  }

  shell::updateStatus(state, Port::clockNowMs());
  // Choose once per terminal request. The queued snapshot owns the choice.
  state.powerFace = static_cast<shell::PowerFace>(
      Port::faceRandom() % static_cast<uint32_t>(shell::PowerFace::count));
  const auto id = Port::submit(action);
  state.keyDown = false;
  state.touchDown = false;
  if (!id) {
    if (action == shell::PowerAction::sleep) {
      Port::restoreRadios();
    }
    Port::clearTerminal();
    state.page = shell::Page::power;
    state.powerMessage = "Display unavailable";
    Port::log(state.powerMessage);
  }
}

template<class Port>
void finishPowerAction(shell::State& state, shell::PowerAction action) {
  Port::refreshBattery();
  if (action == shell::PowerAction::sleep) {
    if (state.battery.supply != power::Supply::battery) {
      Port::restoreRadios();
      state.page = shell::Page::power;
      state.powerMessage = "Sleep needs battery power";
      Port::supplyChanged();
      return;
    }
    const auto sleepStarted = Port::prepare();
    const bool modemStopped = Port::modemStopped();
#ifdef ATLAS_STANDBY_TRIAL
    const bool keepRegistered = Port::messagesEnabled();
    const bool callActive = state.phone.controlsCall();
    if (Port::inputDuringFrame() || callActive) {
      Port::restoreRadios();
      state.page = callActive ? shell::Page::home : shell::Page::power;
      state.powerMessage = callActive ? nullptr : "Sleep canceled by input";
      Port::interrupted(modemStopped, callActive);
      return;
    }
#endif
    power::StandbyService service = nullptr;
#ifdef ATLAS_STANDBY_TRIAL
    Port::startPolling();
    if (keepRegistered) service = Port::service;
#endif
    const auto result = Port::sleep(modemStopped, service, sleepStarted);
    if (result == power::SleepResult::keyboard) {
      Port::keyboardWake();
      state.page = shell::Page::home;
#ifdef ATLAS_STANDBY_TRIAL
      if (keepRegistered) {
        Port::reconcile();
      }
    } else if (result == power::SleepResult::cellular) {
      Port::log(state.phone.controlsCall() ? "power woke for call" : "power woke for saved SMS");
      state.page = shell::Page::home;
      Port::markCellularWake();
      Port::resleep(!state.phone.controlsCall() && Port::refreshHistory());
#endif
    } else if (result == power::SleepResult::keypadUnavailable) {
      state.keyboardAvailable = false;
      state.page = shell::Page::power;
      state.powerMessage = "Keypad unavailable. Retrying";
      Port::log(state.powerMessage);
    } else {
      Port::log(result == power::SleepResult::otherWake
                         ? "power woke on USB recovery" : "power sleep failed");
      state.page = shell::Page::power;
      state.powerMessage = result == power::SleepResult::otherWake
                               ? "Awake on USB" : "Sleep unavailable";
    }
    Port::restoreRadios();
    Port::refreshBattery();
    return;
  }

  const auto result = Port::shutdown();
  state.page = shell::Page::power;
  switch (result) {
    case power::ShutdownResult::externalPower:
      state.powerMessage = "Unplug USB to shut down";
      break;
    case power::ShutdownResult::unavailable:
      state.powerMessage = "Shutdown unavailable";
      break;
    case power::ShutdownResult::stillPowered:
      state.powerMessage = "Board stayed powered";
      break;
  }
  Port::log(state.powerMessage);
}

template<class Port>
bool completeTerminal(shell::State& state, Terminal pending, bool received,
                      const shell::FrameCompletion& frame) {
  if (!pending.id) return false;

  const bool matches = received && frame.request.id == pending.id;
  if (!matches && !shell::terminalExpired(pending.submittedUs, Port::metricsTime())) return false;
  const auto action = pending.action;
  const auto id = pending.id;
  pending.id = 0;
  pending.action = shell::PowerAction::none;
  if (matches && shell::terminalSucceeded(id, frame.request, frame.result, frame.finishedUs)) {
    finishPowerAction<Port>(state, action);
  } else {
    Port::cancel(id);
    if (action == shell::PowerAction::sleep) {
      Port::restoreRadios();
      Port::displayFailed();
    }
    state.page = shell::Page::power;
    state.powerMessage = "Display failed. Power unchanged.";
    Port::aborted(id);
  }
  return true;
}
}
