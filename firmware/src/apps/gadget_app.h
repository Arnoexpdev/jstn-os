#pragma once
#include "gadget.h"

namespace gadget {
constexpr int barHeight = 32, headerY = 36, headerHeight = 34;
constexpr int backX = 12, backWidth = 66, stopX = 167, stopWidth = 61;

enum class Route { handled, back, shade };

// The shell owns which page is visible and acknowledges each displayed layout.
// A Start press changes the layout. A held contact and stale frame events must
// never be interpreted as presses on the new controls.
template<class Output>
class App {
 public:
  explicit App(Output& output) : device_(output) {}
  Controller<Output>& device() { return device_; }
  const View& view() const { return device_.view(); }

  void foreground(bool visible, bool inputLost = false) {
    visible_ = visible;
    if (!visible || inputLost) device_.stop();
  }

  Route key(uint8_t code, char value, bool down, uint64_t now, bool presented) {
    if (!visible_ || !presented) return Route::handled;
    if (!view().active && down && (value == '\b' || value == '\x1b')) return Route::back;
    device_.key(code, value, down, now);
    return Route::handled;
  }

  Route touch(int x, int y, bool down, bool first, uint64_t now, bool presented) {
    if (!visible_ || !presented) return Route::handled;
    if (down && (!inside(x, 0, 240) || !inside(y, 0, 320))) {
      device_.stop();
      return Route::handled;
    }
    if (first && down) {
      if (y < barHeight) {
        device_.stop();
        return Route::shade;
      }
      if (inside(y, headerY, headerHeight)) {
        if (inside(x, backX, backWidth)) {
          device_.stop();
          return Route::back;
        }
        if (view().active && inside(x, stopX, stopWidth)) {
          device_.stop();
          return Route::handled;
        }
      }
      if (!view().active && inside(x, 12, 216) && inside(y, startY, startHeight)) {
        device_.start();
        return Route::handled;
      }
    }
    device_.touch(x, y, down, first, now);
    return Route::handled;
  }
 private:
  Controller<Output> device_;
  bool visible_ = false;
};
}  // namespace gadget
