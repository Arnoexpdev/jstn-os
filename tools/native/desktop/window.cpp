#include "window.h"

namespace desktop {
Window::Window(int w, int h, int lw, int lh)
    : window(SDL_CreateWindow("Atlas OS", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI),
             SDL_DestroyWindow), logicalWidth(lw), logicalHeight(lh) {}

raster::Outcome Window::present(const shell::State& state, shell::FrameRequest frame) {
  const raster::Outcome failed{frame.id, false};
  auto* surface = window ? SDL_GetWindowSurface(handle()) : nullptr;
  if (!surface || surface->w <= 0 || surface->h <= 0 ||
      surface->w > 65535 || surface->h > 65535) return failed;
  const int w = surface->w, h = surface->h;
  if (!canvas || canvas->nativeWidth() != w || canvas->nativeHeight() != h) {
    canvas.reset(new raster::Framebuffer(logicalWidth, logicalHeight, w, h));
    output.resize(size_t(w) * h);
  }
  const shell::Capabilities mode{uint16_t(w), uint16_t(h), "SDL2", true, true};
  const auto result = canvas->render(state, frame, mode);
  if (!result.complete) return failed;
  const auto& fit = canvas->viewport();
  for (int row = 0; row < h; ++row) {
    for (int col = 0; col < w; ++col) {
      int x = col, y = row;
      output[size_t(row)*w+col] = !fit.inverse(x,y) ? 0xff404040u :
          canvas->black(x,y) ? 0xff000000u : 0xffffffffu;
    }
  }
  if (SDL_LockSurface(surface)) return failed;
  const int error = SDL_ConvertPixels(w, h, SDL_PIXELFORMAT_ARGB8888, output.data(), w*4,
                                      surface->format->format, surface->pixels, surface->pitch);
  SDL_UnlockSurface(surface);
  if (error || SDL_UpdateWindowSurface(handle())) return failed;
  return result;
}

bool Window::map(int& x, int& y) const {
  if (!canvas) return false;
  int w, h;
  SDL_GetWindowSize(handle(), &w, &h);
  if (x < 0 || y < 0 || x >= w || y >= h) return false;
  x = int64_t(x) * canvas->nativeWidth() / w;
  y = int64_t(y) * canvas->nativeHeight() / h;
  return canvas->toReference(x,y);
}
}
