#include "window.h"
#include "../headless/fixture_storage.h"
#include <iostream>

int main() {
  fixture::failReads(false);
  if (SDL_Init(SDL_INIT_VIDEO)) return 1;
  {
    desktop::Window window(240,320,240,320);
    shell::State state;
    shell::FrameRequest frame;
    frame.id = 19;
    frame.full = true;
    desktop::Window invalid(240,320,0,0);
    const auto failure = invalid.present(state, frame);
    if (failure.complete || failure.id != frame.id) return 1;
    auto result = window.present(state, frame);
    if (!result.complete || result.id != frame.id ||
        SDL_SaveBMP(SDL_GetWindowSurface(window.handle()), "home.bmp")) {
      std::cerr << SDL_GetError();
      return 1;
    }
  }
  SDL_Quit();
}
