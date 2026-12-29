#pragma once

#include <cstdint>
#include <cstring>

namespace online {
constexpr unsigned maxNetworks = 12;
enum class Security : uint8_t { open, personal, unsupported };
struct Network {
  char name[33]{};
  Security security = Security::open;
  bool saved = false;
  int8_t rssi = 0; // Zero means no observation in this scan.
};

namespace wifi {
constexpr unsigned perPage = 4, minimum = 8, maximum = 63, columns = 32;
constexpr int listY = 94, pitch = 43, footerY = 277, actionY = 191;
constexpr int fieldY = 133, fieldTextX = 23, toolsY = 203, padY = 195;
constexpr char extraSymbols[] = "!%&*=<>[]{}|~^`\\";
static_assert(sizeof(extraSymbols) == 17, "two rows of eight symbols");

inline unsigned strength(int8_t rssi) {
  return !rssi ? 0 : rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -77 ? 2 : 1;
}
inline const char* signal(int8_t rssi) {
  const char* const labels[] = {"Unknown", "Weak", "Fair", "Good", "Excellent"};
  return labels[strength(rssi)];
}
inline const char* security(Security value) {
  return value == Security::open ? "Open" : value == Security::personal ? "Personal" : "Unsupported";
}
inline bool hit(int x, int y, int left, int top, int width, int height) {
  return x >= left && x < left + width && y >= top && y < top + height;
}

// Only the current, explicitly revealed draft may be painted. Never load
// a password from the saved network book here.
struct Field {
  unsigned size = 0, cursor = 0;
  bool visible = false, caps = false, symbols = false;
  char preview[maximum + 1]{};
  void hide() {
    visible = false;
    volatile char* p = preview;
    for (unsigned i = 0; i < sizeof preview; ++i) p[i] = 0;
  }
  void clear() {
    hide();
    size = cursor = 0;
    caps = symbols = false;
  }
  bool valid() const { return size >= minimum && size <= maximum; }
  int scale() const { return size <= 16 ? 2 : 1; }
  int lineY() const { return fieldY + (scale() == 2 ? 14 : 9); }
  void place(int x, int y) {
    const unsigned line = scale() == 2 || y < fieldY + 21 ? 0 : columns;
    const int step = scale() * 6;
    const unsigned col = x < fieldTextX ? 0 : (x - fieldTextX + step/2) / step;
    const unsigned pos = line + (col >= columns ? columns : col);
    cursor = pos < size ? pos : size;
  }
};
}
}
