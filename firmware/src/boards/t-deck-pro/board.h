#pragma once

namespace board {
constexpr int i2cSda = 13;
constexpr int i2cScl = 14;
constexpr int keyboardInterrupt = 15;
constexpr int spiSck = 36;
constexpr int spiMosi = 33;
constexpr int spiMiso = 47;
constexpr int displayCs = 34;
constexpr int displayDc = 35;
constexpr int displayReset = 16;
constexpr int displayBusy = 37;
constexpr int displayWidth = 240;
constexpr int displayHeight = 320;
constexpr int touchReset = 38;
constexpr int touchInterrupt = 12;
constexpr int loRaCs = 3;
constexpr int loRaReset = 4;
constexpr int cellularRi = 7;
constexpr int cellularDtr = 8;
constexpr int cellularEnable = 41;
constexpr int cellularPowerKey = 40;
constexpr int cellularUartRx = 11;
constexpr int cellularUartTx = 10;
constexpr int gpsEnable = 39, gpsRx = 44, gpsTx = 43;
constexpr int sdCs = 48;
}
