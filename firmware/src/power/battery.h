#pragma once

namespace power {
enum class Supply { unknown, battery, external };
enum class Charge { unknown, idle, charging, full };

struct Battery {
  int percent = -1;
  int millivolts = -1;
  Supply supply = Supply::unknown;
  Charge charge = Charge::unknown;
};

constexpr int lowBatteryPercent = 15;
unsigned long batteryPollInterval(bool saver);
Battery batterySnapshot(int percent, int millivolts, int chargerStatus, int inputStatus);
bool isLow(const Battery& battery);
const char* supplyLabel(Supply supply);
const char* chargeLabel(Charge charge);
}
