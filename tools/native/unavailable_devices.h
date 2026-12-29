#pragma once
#include "offline_telephony.h"

// Both Linux presenters use these bindings. Input and private storage
// are supplied separately. None of these hooks operate on host devices.
namespace offline {
inline radio::State radioState() { return radio::State::unavailable; }
inline radio::ToggleResult radioSet(bool) { return {false, radioState()}; }
inline power::Battery battery() { return {}; }

inline void bindTelephony(shell::State& screen) {
  screen.voiceAvailable = false;
  screen.cellular = {};
  screen.cellular.modem = cellular::Modem::unavailable;
}

inline void refusePower(shell::State& screen) {
  screen.powerAction = shell::PowerAction::none;
  screen.powerMessage = "Power unavailable";
}
}
