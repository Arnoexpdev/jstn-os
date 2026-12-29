#include "shell.h"

#include <cstdio>
#include <cstring>

namespace {
const char* linkLabel(shell::LinkState state) {
  switch (state) {
    case shell::LinkState::off: return "off";
    case shell::LinkState::disconnected: return "down";
    case shell::LinkState::connected: return "on";
    case shell::LinkState::unavailable: return "--";
  }
  return "--";
}

const char* chargeLabel(shell::ChargeState state) {
  switch (state) {
    case shell::ChargeState::idle: return "idle";
    case shell::ChargeState::charging: return "chg";
    case shell::ChargeState::full: return "full";
    case shell::ChargeState::unavailable: return "--";
  }
  return "--";
}

shell::LinkState radioLink(radio::State state) {
  switch (state) {
    case radio::State::on: return shell::LinkState::connected;
    case radio::State::off: return shell::LinkState::off;
    case radio::State::unavailable: return shell::LinkState::unavailable;
  }
  return shell::LinkState::unavailable;
}

shell::LinkState cellularLink(const cellular::Snapshot& cell) {
  using shell::LinkState;
  if (cell.modem == cellular::Modem::off) return LinkState::off;
  if (cell.modem != cellular::Modem::ready) return LinkState::unavailable;
  if (cellular::registered(cell.network)) return LinkState::connected;
  if (cell.network != cellular::Network::unknown ||
      cell.sim == cellular::Sim::absent || cell.sim == cellular::Sim::locked) {
    return LinkState::disconnected;
  }
  return LinkState::unavailable;
}

shell::ChargeState statusCharge(power::Charge charge) {
  switch (charge) {
    case power::Charge::idle: return shell::ChargeState::idle;
    case power::Charge::charging: return shell::ChargeState::charging;
    case power::Charge::full: return shell::ChargeState::full;
    case power::Charge::unknown: return shell::ChargeState::unavailable;
  }
  return shell::ChargeState::unavailable;
}
}

namespace shell {
bool updateStatus(State& state, uint64_t nowMs) {
  if (state.status.fixture) return false;

  StatusSnapshot next;
  next.date = clocksvc::read(state.clock, nowMs, next.time);
  next.networkTime = state.clock.fromNetwork;
  next.timeWaiting = state.timeWaiting;
  next.offsetMinutes = next.networkTime ? state.clock.offsetMinutes : 0;
  next.cellular = state.cellularStopping ? LinkState::unavailable : cellularLink(state.cellular);
  if (next.cellular == LinkState::connected) next.signal = cellular::bars(state.cellular);
  next.wifi = radioLink(state.preferences.wifi);
  if (state.internet.enabled && next.wifi == LinkState::connected && !state.internet.wifiConnected)
    next.wifi = LinkState::disconnected;
  next.mobileData = state.internet.mobileUp;
  next.bluetooth = radioLink(state.preferences.bluetooth);
  if (state.battery.percent >= 0 && state.battery.percent <= 100) {
    next.battery = state.battery.percent;
  }
  next.charge = statusCharge(state.battery.charge);
  next.lowBattery = power::isLow(state.battery);
  next.unreadMessages = state.unreadCount != 0;

  const auto& previous = state.status;
  const bool sourceChanged = previous.networkTime != next.networkTime ||
                             previous.timeWaiting != next.timeWaiting ||
                             previous.offsetMinutes != next.offsetMinutes;
  const bool changed = (state.page == Page::dateTime && sourceChanged) ||
                       std::strcmp(previous.time, next.time) != 0 ||
                       previous.date.day != next.date.day || previous.date.month != next.date.month ||
                       previous.date.year != next.date.year ||
                       previous.cellular != next.cellular || previous.signal != next.signal ||
                       previous.mobileData != next.mobileData || previous.wifi != next.wifi || previous.bluetooth != next.bluetooth ||
                       previous.battery != next.battery || previous.charge != next.charge ||
                       previous.lowBattery != next.lowBattery ||
                       previous.unreadMessages != next.unreadMessages;
  state.status = next;
  return changed;
}

StatusLines formatStatus(const StatusSnapshot& status) {
  char signal[8];
  if (status.cellular == LinkState::connected && status.signal >= 0 && status.signal <= 5) {
    std::snprintf(signal, sizeof(signal), "%d/5", status.signal);
  } else if (status.cellular == LinkState::connected) {
    std::snprintf(signal, sizeof(signal), "on --");
  } else {
    std::snprintf(signal, sizeof(signal), "%s", linkLabel(status.cellular));
  }

  char battery[6];
  if (status.battery >= 0 && status.battery <= 100) {
    std::snprintf(battery, sizeof(battery), "%d%%", status.battery);
  } else {
    std::snprintf(battery, sizeof(battery), "--");
  }

  StatusLines lines{};
  char date[clocksvc::dateCapacity];
  clocksvc::formatDate(status.date, date);
  std::snprintf(lines.first, sizeof(lines.first), "%.5s%s%s  Cell %s%s",
                status.time, date[0] ? " " : "", date, signal, status.fixture ? "  DEMO" : "");
  std::snprintf(lines.second, sizeof(lines.second), "WiFi %s  BT %s  Bat %.4s %s%s",
                linkLabel(status.wifi), linkLabel(status.bluetooth),
                battery, chargeLabel(status.charge), status.lowBattery ? " LOW" : "");
  return lines;
}
}
