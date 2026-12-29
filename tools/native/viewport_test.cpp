#include "headless/fixture_storage.h"
#include "shell/viewport.h"
#include "shell/shell.h"
#include <cassert>
#include <initializer_list>

int main() {
  fixture::failReads(false);
  for (const auto& view : {shell::Viewport::fit(800, 480, 240, 320),
                           shell::Viewport::fit(720, 1280, 360, 640)}) {
    for (int row = 0; row < view.logicalHeight; ++row) {
      for (int column = 0; column < view.logicalWidth; ++column) {
        int x = column, y = row;
        assert(view.forward(x, y) && view.inverse(x, y));
        assert(x == column && y == row);
      }
    }
    for (size_t row = 0; row < shell::appCount; ++row) {
      shell::State state;
      if (row >= shell::homeRows) assert(shell::tap(state, shell::homeDownX, shell::homeArrowY));
      int x = shell::rowInset, y = shell::firstRowY + (row - state.homeFirst) * shell::homeRowHeight;
      assert(view.forward(x, y));
      assert(view.inverse(x, y));
      assert(!shell::touchEvent(state, x, y, true));
      assert(shell::touchEvent(state, 0, 0, false));
      assert(state.selection == row && state.page != shell::Page::home);
    }
    for (size_t row = 0; row < shell::settingsCount; ++row) {
      shell::State state;
      assert(shell::tap(state, 20, 170));
      int x = shell::rowInset, y = shell::firstRowY + row * shell::settingsPitch;
      assert(view.forward(x, y) && view.inverse(x, y));
      assert(shell::touchEvent(state, x, y, true));
      assert(state.settingsSelection == row && state.page != shell::Page::app);
    }
    int x = view.left - 1, y = view.top;
    assert(!view.inverse(x, y));
    x = view.left + view.width;
    assert(!view.inverse(x, y));
  }
}
