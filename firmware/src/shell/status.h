#pragma once

#include "../time/time.h"

namespace shell {
enum class LinkState { unavailable, off, disconnected, connected };
enum class ChargeState { unavailable, idle, charging, full };

struct StatusSnapshot {
  // "HH:MM" while the time source is valid, otherwise "--:--".
  char time[clocksvc::textCapacity] = "--:--";
  clocksvc::Date date{};
  bool networkTime = false;
  bool timeWaiting = false;
  int16_t offsetMinutes = 0;
  LinkState cellular = LinkState::unavailable;
  int8_t signal = -1;
  LinkState wifi = LinkState::unavailable;
  LinkState bluetooth = LinkState::unavailable;
  int8_t battery = -1;
  ChargeState charge = ChargeState::unavailable;
  bool lowBattery = false;
  bool unreadMessages = false;
  bool mobileData = false;
  bool fixture = false;
};

struct StatusLines {
  char first[37];
  char second[sizeof("WiFi down  BT down  Bat 100% full LOW")];
};

StatusLines formatStatus(const StatusSnapshot& status);
}
