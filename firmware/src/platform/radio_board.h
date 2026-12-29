#pragma once

#include "../radio/radio.h"

namespace radio_board {
radio::State wifiState();
radio::State bluetoothState();
radio::ToggleResult setWifi(bool enabled);
radio::ToggleResult setBluetooth(bool enabled);
bool turnOff();
}
