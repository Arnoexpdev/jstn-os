#pragma once

#include "../shell/shell.h"
#include "../cellular/bench_observation.h"

namespace apps {
template<class Submit, class Report, class Observe>
cellular::PhoneAction applyPhone(shell::State& state, Submit submit, Report report,
                                 Observe observeCall, uint32_t now = 0) {
  const auto action = state.phone.take(state.appGeneration);
  if (action != cellular::PhoneAction::none) {
    if (!state.preferences.cellularEnabled && action == cellular::PhoneAction::dial) {
      state.phoneFeedback = "Cellular is off";
      return action;
    }
    const char* number = state.phone.draft().number;
    const bool submitted = submit(action, number);
    report(action, submitted);
    if (submitted) {
      state.phoneFeedback = nullptr;
      state.phone.submitted(action, now);
      if (action == cellular::PhoneAction::dial) {
        cellular::VoiceObservation observation;
        observation.event = cellular::VoiceEvent::dialing;
        observeCall(observation, number);
      }
    } else {
      state.phoneFeedback = "Modem busy or offline. Retry.";
    }
  }
  return action;
}
}
