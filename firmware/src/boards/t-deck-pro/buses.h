#pragma once
#include "board.h"
#include <stdint.h>

namespace board {
struct I2cConfig {
  static constexpr unsigned timeoutMs = 25;
  static constexpr uint8_t fuelGaugeAddress = 0x55, chargerAddress = 0x6b;
};
struct SpiConfig {
  static constexpr uint32_t panelClockHz = 2000000, cardClockHz = 2000000;
};
// Called once by each selected firmware entrypoint, at its original location.
// Keep the SDK's default clock and original ignored begin result.
template<class WireBus>
inline void initializeI2c(WireBus& bus) {
  bus.begin(i2cSda, i2cScl);
  bus.setTimeOut(I2cConfig::timeoutMs);
}
// Runs on the existing display caller/worker. Vendor init/recovery may call
// SPI.begin() again; this helper does not change that SDK-owned behavior.
template<class Gpio, class SpiBus>
inline void initializeSharedSpi(SpiBus& bus) {
  Gpio::high(loRaCs);
  Gpio::high(loRaReset);
  Gpio::high(sdCs);
  Gpio::high(displayCs);
  bus.begin(spiSck, spiMiso, spiMosi, displayCs);
}
}
