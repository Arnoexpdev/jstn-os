#pragma once
#include "board.h"
#include <stdint.h>

namespace board {
struct TouchConfig {
  static constexpr uint8_t address = 0x1a;
  static constexpr int width = displayWidth, height = displayHeight;
};
}
