#include "../shell/view.h"
#include "../shell/paint.h"
#include "../platform/display.h"

namespace shell {
bool render(const State& state, bool full, bool statusOnly, PowerAction terminal) {
  constexpr int16_t kStatusHeight = 32;
  auto& panel = display::beginFrame(full, statusOnly ? kStatusHeight : 0);
  const Capabilities mode{240, 320, "e-paper", state.keyboardAvailable, state.touchAvailable};
  do {
    paint(panel, state, terminal, mode);
  } while (panel.nextPage());
  return full;
}
}
