#pragma once
#include "battery.h"
#include <stddef.h>
#include <stdint.h>

namespace power {
enum class ShutdownResult { externalPower, unavailable, stillPowered };

// The board owns both the shared bus and the two device addresses.
template<class Bus>
class Gauge {
 public:
  Gauge(Bus& bus, uint8_t fuel, uint8_t charger) : bus(bus), fuel(fuel), charger(charger) {}

  Battery sample() {
    const int millivolts = read(fuel, 0x08, 2);
    const int percent = read(fuel, 0x2c, 2);
    const int status = read(charger, 0x0b, 1);
    const int input = read(charger, 0x11, 1);
    return batterySnapshot(percent, millivolts, status, input);
  }

  template<class Wait>
  ShutdownResult shutdown(Wait wait) {
    const auto battery = sample();
    if (battery.supply == Supply::external) return ShutdownResult::externalPower;
    if (battery.supply != Supply::battery || battery.millivolts < 0)
      return ShutdownResult::unavailable;
    const int control = read(charger, 0x09, 1);
    if (control < 0) return ShutdownResult::unavailable;

    // Preserve timer, JEITA voltage and QON reset. Clear one-shot commands
    // and BATFET delay, set only the existing disable bit.
    bus.beginTransmission(charger);
    bus.write(uint8_t(0x09));
    bus.write(uint8_t((control & 0x54) | 0x20));
    if (bus.endTransmission() != 0) return ShutdownResult::unavailable;
    wait(300);
    return ShutdownResult::stillPowered;
  }

 private:
  int read(uint8_t address, uint8_t reg, size_t length) {
    bus.beginTransmission(address);
    bus.write(reg);
    if (bus.endTransmission(false) != 0 || bus.requestFrom(address, length, true) != length)
      return -1;
    const int low = bus.read();
    if (length == 1) return low;
    const int high = bus.read();
    if (low < 0 || high < 0) return -1;
    return low | (high << 8);
  }

  Bus& bus;
  uint8_t fuel, charger;
};
}
