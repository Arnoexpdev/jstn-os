#pragma once
#include "radio.h"

namespace radio {
struct Adapter {
  bool (*apply)(bool);
  State (*observe)();
  ToggleResult change(bool enabled) const { return set(enabled, apply, observe); }
};

inline bool turnOff(const Adapter& wifi, const Adapter& bluetooth) {
  const bool wifiOff = wifi.change(false).applied;
  const bool bluetoothOff = bluetooth.change(false).applied;
  return wifiOff && bluetoothOff;
}
}
