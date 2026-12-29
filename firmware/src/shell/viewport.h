#pragma once
#include <cstdint>

namespace shell {
struct Capabilities {
  uint16_t width, height;
  const char* type;
  bool keyboard, pointer;
};

// The host clips drawing to this centered rectangle and rejects input in its bars.
struct Viewport {
  int left, top, width, height, logicalWidth, logicalHeight;
  static Viewport fit(int w, int h, int lw, int lh) {
    if (w <= 0 || h <= 0 || lw <= 0 || lh <= 0) return {};
    int width = w, height = h;
    if (int64_t(w) * lh > int64_t(h) * lw) width = int64_t(h) * lw / lh;
    else height = int64_t(w) * lh / lw;
    return {(w - width) / 2, (h - height) / 2, width, height, lw, lh};
  }
  bool forward(int& x, int& y) const {
    if (width <= 0 || height <= 0 || x < 0 || y < 0 || x >= logicalWidth || y >= logicalHeight) return false;
    x = left + (int64_t(x) * width + logicalWidth - 1) / logicalWidth;
    y = top + (int64_t(y) * height + logicalHeight - 1) / logicalHeight;
    return x < left + width && y < top + height;
  }
  bool inverse(int& x, int& y) const {
    if (x < left || y < top || x >= left + width || y >= top + height) return false;
    x = int64_t(x - left) * logicalWidth / width;
    y = int64_t(y - top) * logicalHeight / height;
    return true;
  }
};
}
