#pragma once
#include "shell/render_queue.h"
#include "shell/viewport.h"
#include <string>
#include <vector>

namespace raster {
struct Outcome {
  uint32_t id;
  bool complete;
};

// Packed PBM rows, high bit first. The painter uses reference layout coordinates.
class Framebuffer {
 public:
  Framebuffer(int width, int height, int nativeWidth, int nativeHeight);
  int nativeWidth() const { return nativeW; }
  int nativeHeight() const { return nativeH; }
  bool toReference(int& x, int& y) const {
    return drawable.inverse(x,y) && layout.inverse(x,y);
  }
  const shell::Viewport& viewport() const { return drawable; }
  const std::vector<uint8_t>& pixels() const { return bits; }
  bool black(int x, int y) const;
  Outcome render(const shell::State&, const shell::FrameRequest&, const shell::Capabilities&);
  void setCursor(int x, int y) { cursorX = x; cursorY = y; }
  void setTextSize(uint8_t s) { scale = s ? s : 1; }
  void setTextColor(uint16_t c) { ink = c; }
  void fillScreen(uint16_t);
  void fillRect(int x, int y, int w, int h, uint16_t);
  void drawRect(int x, int y, int w, int h, uint16_t);
  void drawFastHLine(int x, int y, int w, uint16_t c) { fillRect(x,y,w,1,c); }
  void fillCircle(int x, int y, int radius, uint16_t);
  void write(uint8_t);
  void print(char c) { write(c); }
  void print(char* s) { print(static_cast<const char*>(s)); }
  void print(const char* s) { if (s) while (*s) write(*s++); }
  template<typename T> void print(T value) { print(std::to_string(value).c_str()); }

 private:
  shell::Viewport layout, drawable;
  int nativeW, nativeH, stride, limit;
  std::vector<uint8_t> bits;
  int cursorX = 0, cursorY = 0, scale = 1;
  uint16_t ink = 0;
  bool initialized = false;
};
}
