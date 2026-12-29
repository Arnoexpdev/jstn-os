#pragma once
#include "apps/phone.h"
#include "apps/telephony.h"

namespace offline {
inline bool poll(shell::State& state, uint32_t now) {
  state.voiceAvailable = false;
  return apps::pollTelephony(state, {false,false}, now,
      [](shell::State& screen, uint32_t) {
        return apps::applyPhone(screen,
            [](cellular::PhoneAction, const char*) { return false; },
            [](cellular::PhoneAction, bool) {}, [](cellular::VoiceObservation, const char*) {});
      },
      [](apps::Registration, uint32_t) { return false; },
      [] {
        cellular::Snapshot result;
        result.modem = cellular::Modem::unavailable;
        return result;
      }, [](const cellular::Snapshot&, bool) {});
}
}
