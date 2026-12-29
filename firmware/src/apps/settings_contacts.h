#pragma once

#include "../shell/shell.h"
#include "../diagnostics/log.h"
#include "../os/hal/files.h"

namespace apps {
template<class Native>
inline void applySettingsContacts() {
  auto& state = Native::state();
  using Timing = typename Native::Timing;
  if (state.settingsAction != settings::Item::none) {
    const bool cellular = state.settingsAction == settings::Item::cellular;
    if (cellular && (state.phone.controlsCall() || !state.phone.touchReady() ||
                     state.cellularStopping || state.compose.sending || Native::smsService().active())) {
      state.preferences.error = settings::Error::busy;
    } else {
      settings::toggle(state.preferences, state.settingsAction, Native::wifiControl(), Native::bluetoothControl());
      if (cellular && state.preferences.error == settings::Error::none) {
        state.retryNetworkTime = state.preferences.cellularEnabled && state.automaticTime;
        state.phoneFeedback = nullptr;
      }
    }
    state.settingsAction = settings::Item::none;
  }
  if (state.timeApply) {
    shell::applyTime(state, Native::clockNowMs());
  }
  if (state.contactAction != shell::ContactAction::none) {
    const auto action = state.contactAction;
    const auto writeStartUs = Native::metricsTime();
    const auto result = shell::applyContactAction(state, Native::kContactKey());
    Native::recordTiming(Timing::storageWrite, writeStartUs, Native::metricsTime());
    Native::recordEvent(result == contacts::ChangeResult::saved ? diagnostics::Event::contactWrite
                                                        : diagnostics::Event::contactWriteFailed,
                static_cast<int32_t>(result));
    Native::serial().printf("contacts action=%s result=%d count=%u\n",
                  action == shell::ContactAction::save ? "save" : "delete",
                  static_cast<int>(result), static_cast<unsigned>(state.contactBook.count));
  }
}
}
