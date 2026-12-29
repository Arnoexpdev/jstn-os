#include "framebuffer.h"
#include "shell/paint.h"
#include <algorithm>

namespace raster {
namespace {
#include "font.inc"
static_assert(sizeof font == 256 * 5, "Incomplete classic font");
// Half-open edges correspond to Viewport::inverse, including fractional scales.
int edge(int value, int extent, int reference) {
  value = std::max(0, std::min(value, reference));
  return (int64_t(value) * extent + reference - 1) / reference;
}
}

Framebuffer::Framebuffer(int w, int h, int nw, int nh)
    : layout(shell::Viewport::fit(w,h,240,320)),
      drawable(shell::Viewport::fit(nw,nh,w,h)),
      nativeW(nw), nativeH(nh), stride(w > 0 ? (w-1)/8+1 : 0), limit(h),
      bits(layout.width && layout.height ? size_t(stride)*h : 0) {}

bool Framebuffer::black(int x, int y) const {
  return !bits.empty() && x >= 0 && y >= 0 && x < drawable.logicalWidth &&
         y < drawable.logicalHeight && (bits[size_t(y)*stride+x/8] & (128 >> (x%8)));
}

Outcome Framebuffer::render(const shell::State& state, const shell::FrameRequest& frame,
                            const shell::Capabilities& mode) {
  if (bits.empty() || !drawable.width || !drawable.height)
    return {frame.id, false};
  if (frame.statusOnly && !frame.full && initialized && frame.terminal == shell::PowerAction::none) limit = layout.top + edge(32,layout.height,layout.logicalHeight);
  shell::paint(*this,state,frame.terminal,mode);
  limit = drawable.logicalHeight;
  initialized = true;
  return {frame.id, true};
}

void Framebuffer::fillScreen(uint16_t c) {
  if (!bits.empty()) std::fill_n(bits.begin(),size_t(stride)*limit,0);
  if (!c) fillRect(0,0,layout.logicalWidth,layout.logicalHeight,c);
}

void Framebuffer::fillRect(int x, int y, int w, int h, uint16_t c) {
  if (bits.empty() || w <= 0 || h <= 0) return;
  const int left = layout.left + edge(x,layout.width,layout.logicalWidth);
  const int right = layout.left + edge(x+w,layout.width,layout.logicalWidth);
  const int top = layout.top + edge(y,layout.height,layout.logicalHeight);
  const int bottom = std::min(limit,layout.top + edge(y+h,layout.height,layout.logicalHeight));
  for (int row = top; row < bottom; ++row) {
    for (int col = left; col < right; ++col) {
      auto& byte = bits[size_t(row)*stride+col/8];
      const unsigned mask = 128 >> (col%8);
      if (c) byte &= ~mask;
      else byte |= mask;
    }
  }
}

void Framebuffer::drawRect(int x, int y, int w, int h, uint16_t c) {
  if (w <= 0 || h <= 0) return;
  drawFastHLine(x,y,w,c);
  drawFastHLine(x,y+h-1,w,c);
  fillRect(x,y,1,h,c);
  fillRect(x+w-1,y,1,h,c);
}

void Framebuffer::fillCircle(int cx, int cy, int radius, uint16_t c) {
  int y = radius, error = 1-radius;
  for (int x = 0; x <= y; ++x) {
    for (int sign : {-1,1}) {
      fillRect(cx+sign*x,cy-y,1,2*y+1,c);
      fillRect(cx+sign*y,cy-x,1,2*x+1,c);
    }
    if (error >= 0) error -= 2*--y;
    error += 2*x+3;
  }
}

void Framebuffer::write(uint8_t ch) {
  if (ch == '\r') return;
  if (ch == '\n' || cursorX+6*scale > layout.logicalWidth) {
    cursorX = 0;
    cursorY += 8*scale;
    if (ch == '\n') return;
  }
  if (ch >= 176) ++ch; // GFX default legacy CP437 mapping
  for (int col = 0; col < 5; ++col)
    for (int row = 0; row < 8; ++row)
      if (font[5*ch+col] & (1 << row))
        fillRect(cursorX+scale*col,cursorY+scale*row,scale,scale,ink);
  cursorX += 6*scale;
}
}
