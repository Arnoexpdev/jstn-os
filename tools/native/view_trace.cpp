#include "headless/fixture_storage.h"
// Exercise the current painter with deterministic, synthetic shell state.
#include "shell/shell.h"
#include <iostream>
#include "view_cases.h"

namespace trace {
struct Canvas {
  template<class... Args>
  void record(const char* op, Args... args) {
    std::cout << op;
    int unused[] = {0, ((std::cout << ' ' << args), 0)...};
    (void)unused;
    std::cout << '\n';
  }
#define DRAW(name) template<class... Args> void name(Args... args) { record(#name, args...); }
  DRAW(setCursor)
  DRAW(setTextSize)
  DRAW(setTextColor)
  DRAW(fillScreen)
  DRAW(fillCircle)
  DRAW(fillRect)
  DRAW(drawRect)
  DRAW(drawFastHLine)
  DRAW(print)
  DRAW(write)
#undef DRAW
  bool nextPage() { return false; }
};
}

#include "shell/paint.h"

int main(int argc, char**) {
  fixture::failReads(false);
  viewCases([&](const shell::State& state, shell::PowerAction action) {
    trace::Canvas canvas;
    const shell::Capabilities mode = argc > 1 ? shell::Capabilities{800, 480, "LCD", true, false}
                                               : shell::Capabilities{240, 320, "e-paper", state.keyboardAvailable, state.touchAvailable};
    shell::paint(canvas, state, action, mode);
  });
}
