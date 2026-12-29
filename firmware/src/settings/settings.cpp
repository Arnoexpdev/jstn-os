#include "settings.h"

#include <stdint.h>

#include "../os/hal/blob_store.h"

namespace {
constexpr char kCellularKey[] = "cell_power";
constexpr char kKey[] = "preferences";
constexpr uint8_t kVersion = 1;
constexpr uint8_t kWifi = 1;
constexpr uint8_t kBluetooth = 2;
constexpr uint8_t kSaver = 4;
constexpr uint8_t kCellularMessages = 8;

void revertRadio(settings::State& state, radio::State& observed, radio::State previous,
                 const settings::Radio& device, settings::Error error) {
  state.error = error;
  if (observed == previous) {
    return;
  }
  if (previous == radio::State::unavailable) {
    state.error = settings::Error::restore;
    return;
  }
  const auto restored = device.set(previous == radio::State::on);
  observed = restored.state;
  if (observed != previous) {
    state.error = settings::Error::restore;
  }
}
}

namespace settings {

LoadResult load(Values& values) {
  values = Values{};
  uint8_t bytes[2]{};
  size_t size = sizeof(bytes);
  const auto result = storage::read(kKey, bytes, size);
  if (result == storage::ReadResult::missing) {
    return LoadResult::defaults;
  }
  if (result != storage::ReadResult::ok || size != sizeof(bytes) || bytes[0] != kVersion ||
      (bytes[1] & ~(kWifi | kBluetooth | kSaver | kCellularMessages))) {
    return LoadResult::error;
  }
  values.wifi = (bytes[1] & kWifi) != 0;
  values.bluetooth = (bytes[1] & kBluetooth) != 0;
  values.batterySaver = (bytes[1] & kSaver) != 0;
  values.cellularMessages = (bytes[1] & kCellularMessages) != 0;
  return LoadResult::saved;
}

bool save(const Values& values) {
  const uint8_t flags = (values.wifi ? kWifi : 0) |
                        (values.bluetooth ? kBluetooth : 0) |
                        (values.batterySaver ? kSaver : 0) |
                        (values.cellularMessages ? kCellularMessages : 0);
  const uint8_t bytes[] = {kVersion, flags};
  return storage::write(kKey, bytes, sizeof(bytes));
}

void restoreRadios(State& state, const Radio& wifi, const Radio& bluetooth) {
  const auto wifiResult = wifi.set(state.saved.wifi);
  const auto bluetoothResult = bluetooth.set(state.saved.bluetooth);
  state.wifi = wifiResult.state;
  state.bluetooth = bluetoothResult.state;
  if (!wifiResult.applied || !bluetoothResult.applied) {
    state.error = Error::radio;
  }
}

void start(State& state, const Radio& wifi, const Radio& bluetooth) {
  state.error = load(state.saved) == LoadResult::error ? Error::read : Error::none;
  uint8_t value = 0;
  size_t size = sizeof(value);
  const auto result = storage::read(kCellularKey, &value, size);
  // A missing key is the pre-shade policy. Never silently enable on corruption.
  const bool valid = result == storage::ReadResult::ok && size == 1 && value <= 1;
  state.cellularEnabled = result == storage::ReadResult::missing || (valid && value);
  if (result != storage::ReadResult::missing && !valid) state.error = Error::read;
  restoreRadios(state, wifi, bluetooth);
}

void toggle(State& state, Item item, const Radio& wifi, const Radio& bluetooth) {
  if (item == Item::none) {
    return;
  }
  if (item == Item::cellular) {
    const uint8_t value = !state.cellularEnabled;
    if (storage::write(kCellularKey, &value, sizeof(value))) {
      state.cellularEnabled = value;
      state.error = Error::none;
    } else {
      state.error = Error::save;
    }
    return;
  }
  Values next = state.saved;
  if (item == Item::batterySaver || item == Item::cellularMessages) {
    bool& value = item == Item::batterySaver ? next.batterySaver : next.cellularMessages;
    value = !value;
    if (save(next)) {
      state.saved = next;
      state.error = Error::none;
    } else {
      state.error = Error::save;
    }
    return;
  }

  const bool isWifi = item == Item::wifi;
  const Radio& device = isWifi ? wifi : bluetooth;
  radio::State& observed = isWifi ? state.wifi : state.bluetooth;
  bool& requested = isWifi ? next.wifi : next.bluetooth;
  const bool savedValue = requested;
  const radio::State previous = device.observe();
  requested = previous == radio::State::unavailable ? !savedValue : previous != radio::State::on;
  const auto applied = device.set(requested);
  observed = applied.state;
  if (!applied.applied) {
    revertRadio(state, observed, previous, device, Error::radio);
    return;
  }
  if (requested != savedValue && !save(next)) {
    revertRadio(state, observed, previous, device, Error::save);
    return;
  }
  state.saved = next;
  state.error = Error::none;
}

const char* errorMessage(Error error) {
  switch (error) {
    case Error::read: return "Saved preferences unreadable";
    case Error::radio: return "Radio change failed";
    case Error::save: return "Could not save preferences";
    case Error::restore: return "Radio may differ from saved";
    case Error::busy: return "Cellular busy. Try again.";
    case Error::none: return "";
  }
  return "";
}
}
