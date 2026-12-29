#include "radio.h"

namespace radio {
ToggleResult set(bool enabled, bool (*apply)(bool), State (*observe)()) {
  const bool success = apply(enabled);
  const State state = observe();
  const State expected = enabled ? State::on : State::off;
  return {success && state == expected, state};
}

const char* label(State state) {
  switch (state) {
    case State::off: return "Off";
    case State::on: return "On";
    case State::unavailable: return "Unavailable";
  }
  return "Unavailable";
}
}
