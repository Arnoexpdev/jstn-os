#pragma once
#include <stdint.h>

namespace dice {
constexpr int left = 47, top = 71, side = 147;
constexpr int buttonX = 12, buttonY = 254, buttonWidth = 216, buttonHeight = 42;

inline bool hit(int x, int y) {
  return (x >= left && x < left + side && y >= top && y < top + side) ||
         (x >= buttonX && x < buttonX + buttonWidth && y >= buttonY && y < buttonY + buttonHeight);
}

struct State {
  uint32_t rolls = 0;
  uint8_t face = 0;  // No result until the first deliberate roll.
  bool pending = false;

  template<class RandomWord>
  void roll(RandomWord next) {
    // Drop the four surplus values so every face has the same number of inputs.
    constexpr uint32_t limit = UINT32_MAX - UINT32_MAX % 6;
    uint32_t word;
    do { word = next(); } while (word >= limit);
    face = 1 + word % 6;
    ++rolls;
    pending = false;
  }
};
}  // namespace dice
