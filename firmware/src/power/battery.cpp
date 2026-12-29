#include "battery.h"

namespace power {

unsigned long batteryPollInterval(bool saver) {
  return saver ? 10000UL : 2500UL;
}

Battery batterySnapshot(int percent, int millivolts, int chargerStatus, int inputStatus) {
  Battery battery;
  if (millivolts > 0 && millivolts <= 5000) {
    battery.millivolts = millivolts;
    if (percent >= 0 && percent <= 100) {
      battery.percent = percent;
    }
  }

  if (chargerStatus < 0 || inputStatus < 0) {
    return battery;
  }

  const int source = (chargerStatus >> 5) & 7;
  const bool powerGood = (chargerStatus & 0x04) != 0;
  const bool inputGood = (inputStatus & 0x80) != 0;
  const int charging = (chargerStatus >> 3) & 3;
  if (source == 7) {
    return battery;
  }
  if (!inputGood && !powerGood && source == 0 && charging == 0) {
    battery.supply = Supply::battery;
    battery.charge = Charge::idle;
  } else if (inputGood || powerGood) {
    battery.supply = Supply::external;
    battery.charge = charging == 3 ? Charge::full :
                     charging == 0 ? Charge::idle : Charge::charging;
  }
  return battery;
}

bool isLow(const Battery& battery) {
  return battery.percent >= 0 && battery.percent <= lowBatteryPercent;
}

const char* supplyLabel(Supply supply) {
  switch (supply) {
    case Supply::battery: return "Battery";
    case Supply::external: return "External";
    case Supply::unknown: return "Unavailable";
  }
  return "Unavailable";
}

const char* chargeLabel(Charge charge) {
  switch (charge) {
    case Charge::idle: return "Idle";
    case Charge::charging: return "Charging";
    case Charge::full: return "Full";
    case Charge::unknown: return "Unavailable";
  }
  return "Unavailable";
}

}
