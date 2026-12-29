#pragma once
#include "dice.h"
#include <cstdio>
#include <cstring>

namespace dice {
template<class Canvas>
void draw(Canvas& panel, const State& state) {
  constexpr uint16_t ink = 0, paper = 65535;
  constexpr int cx = left + side / 2, cy = top + side / 2;
  auto centered = [&](int y, const char* text) {
    panel.setCursor(cx - 6 * int(std::strlen(text)), y);
    panel.print(text);
  };
  if (state.face) {
    char count[18];
    std::snprintf(count, sizeof(count), "Roll #%lu", static_cast<unsigned long>(state.rolls));
    panel.setCursor(228 - 6 * int(std::strlen(count)), 48);
    panel.print(count);
  }

  // Draw a rounded outline with the same primitives on the host and the panel.
  auto square = [&](int inset, uint16_t color) {
    const int r = 18 - inset, edge = side / 2 - 18;
    panel.fillRect(cx - edge, top + inset, 2 * edge + 1, side - 2 * inset, color);
    panel.fillRect(left + inset, cy - edge, side - 2 * inset, 2 * edge + 1, color);
    panel.fillCircle(cx - edge, cy - edge, r, color);
    panel.fillCircle(cx - edge, cy + edge, r, color);
    panel.fillCircle(cx + edge, cy - edge, r, color);
    panel.fillCircle(cx + edge, cy + edge, r, color);
  };
  square(0, ink);
  square(4, paper);
  auto pip = [&](int x, int y) { panel.fillCircle(cx + 42 * x, cy + 42 * y, 13, ink); };
  if (!state.face) {
    panel.setTextSize(6);
    panel.setCursor(cx - 15, cy - 21);
    panel.print("?");
  }
  if (state.face % 2) pip(0, 0);
  if (state.face >= 2) { pip(-1, -1); pip(1, 1); }
  if (state.face >= 4) { pip(1, -1); pip(-1, 1); }
  if (state.face == 6) { pip(-1, 0); pip(1, 0); }

  panel.setTextSize(2);
  if (state.face) {
    char result[] = "You rolled 0";
    result[sizeof(result) - 2] += state.face;
    centered(228, result);
  } else centered(228, "Six-sided die");
  panel.fillRect(buttonX, buttonY, buttonWidth, buttonHeight, ink);
  panel.setTextColor(paper);
  centered(buttonY + (buttonHeight - 16) / 2, state.face ? "Roll again" : "Roll");
  panel.setTextColor(ink);
  panel.setTextSize(1);
  panel.setCursor(42, 305);
  panel.print("Tap the die or press Enter");
}
}  // namespace dice
