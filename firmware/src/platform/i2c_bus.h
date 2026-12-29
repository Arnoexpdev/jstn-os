#pragma once
#include <Wire.h>
#include "../boards/t-deck-pro/buses.h"

namespace board_bus {
// Explicit binding to the existing shared SDK object, never a second bus owner.
inline TwoWire& i2c() { return Wire; }
// Only the touch driver currently needs these static byte/register operations.
// The dependent Bus keeps unrelated vendor clients independent of this API.
template<class Bus>
struct I2cPort {
  static void beginTransmission(uint8_t address) { i2cBus().beginTransmission(address); }
  static void write(const uint8_t* bytes, size_t count) { i2cBus().write(bytes, count); }
  static uint8_t endTransmission(bool stop) { return i2cBus().endTransmission(stop); }
  static size_t requestFrom(uint8_t address, size_t count, bool stop) { return i2cBus().requestFrom(address, count, stop); }
  static int read() { return i2cBus().read(); }
 private:
  static Bus& i2cBus() { return i2c(); }
};
}
