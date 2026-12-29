#pragma once
#include <stdint.h>

namespace board {
namespace keypad {
constexpr uint8_t kAddress = 0x34;
constexpr uint8_t kRows = 4;
constexpr uint8_t kColumns = 10;
constexpr uint8_t kAltCode = 30;
constexpr uint8_t kSymbolCode = 32;
// Matrix columns count in reverse from the visible left edge.
constexpr char kKeyHints[kRows][kColumns + 1] = {
    "qwertyuiop", "asdfghjkl0", "2zxcvbnm$E", "     -0S0U"};
constexpr char kPlainKeys[kRows][kColumns + 1] = {
    "qwertyuiop", "asdfghjkl\b", "\0zxcvbnm$\n", "\0\0\0\0\0\0\0 "};
constexpr char kSymbolKeys[kRows][kColumns + 1] = {
    "#123()_-+@", "*456/:;'\"\b", "\0" "789?!,.0\n", "\0\0\0\0\0\0" "0 "};
}
struct KeyboardLayout {
  static constexpr uint8_t address = keypad::kAddress;
  static constexpr uint8_t rows = keypad::kRows;
  static constexpr uint8_t columns = keypad::kColumns;
  static constexpr uint8_t altCode = keypad::kAltCode;
  static constexpr uint8_t symbolCode = keypad::kSymbolCode;
  static char hint(unsigned code) {
    return keypad::kKeyHints[(code - 1) / columns][columns - 1 - (code - 1) % columns];
  }
  static char plain(unsigned code) {
    return keypad::kPlainKeys[(code - 1) / columns][columns - 1 - (code - 1) % columns];
  }
  static char symbol(unsigned code) {
    return keypad::kSymbolKeys[(code - 1) / columns][columns - 1 - (code - 1) % columns];
  }
};
}
