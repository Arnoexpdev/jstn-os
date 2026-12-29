#pragma once
#include "framebuffer.h"
#include <SDL.h>
#include <memory>

namespace desktop {
class Window {
 public:
  Window(int width, int height, int logicalWidth, int logicalHeight);
  bool ready() const { return window != nullptr; }
  raster::Outcome present(const shell::State&, shell::FrameRequest);
  bool map(int& x, int& y) const;
  SDL_Window* handle() const { return window.get(); }

 private:
  std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> window;
  int logicalWidth, logicalHeight;
  std::unique_ptr<raster::Framebuffer> canvas;
  std::vector<Uint32> output;
};
}
