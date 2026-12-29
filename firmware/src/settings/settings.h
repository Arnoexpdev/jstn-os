#pragma once

#include "../radio/radio.h"

namespace settings {
struct Values {
  bool wifi = false;
  bool bluetooth = false;
  bool batterySaver = false;
  bool cellularMessages = false;
};

enum class Item { wifi, bluetooth, batterySaver, cellularMessages, cellular, none };
enum class Error { none, read, radio, save, restore, busy };
enum class LoadResult { saved, defaults, error };

struct Radio {
  radio::ToggleResult (*set)(bool enabled);
  radio::State (*observe)();
};

struct State {
  Values saved;
  // Separate from the two-byte legacy preferences and the SMS opt-in.
  bool cellularEnabled = true;
  radio::State wifi = radio::State::unavailable;
  radio::State bluetooth = radio::State::unavailable;
  Error error = Error::none;
};

LoadResult load(Values& values);
bool save(const Values& values);
void start(State& state, const Radio& wifi, const Radio& bluetooth);
void restoreRadios(State& state, const Radio& wifi, const Radio& bluetooth);
void toggle(State& state, Item item, const Radio& wifi, const Radio& bluetooth);
const char* errorMessage(Error error);
}
