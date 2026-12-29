#pragma once
#include "gadget_app.h"

namespace gadget {
template<class Canvas>
void draw(Canvas& p, const View& view, bool touch, bool keyboard) {
  constexpr uint16_t ink = 0, paper = 65535;
  auto label = [&](int x, int y, const char* text) {
    p.setCursor(x, y);
    p.print(text);
  };
  auto button = [&](int x, int y, int w, int h, const char* title, bool selected) {
    if (selected) p.fillRect(x, y, w, h, ink);
    else p.drawRect(x, y, w, h, ink);
    p.setTextColor(selected ? paper : ink);
    label(x + (w - int(strlen(title)) * 6) / 2, y + h / 2 - 4, title);
    p.setTextColor(ink);
  };
  p.setTextSize(1);
  p.setTextColor(ink);
  button(backX, headerY, backWidth, headerHeight, "< Back", false);
  if (!view.active) {
    label(92, 49, "USB Gadget");
    // Keyboard with a space bar and a two-button mouse.
    p.drawRect(71, 93, 65, 34, ink);
    for (int row = 0; row < 2; ++row)
      for (int col = 0; col < 8; ++col)
        p.fillRect(77 + col * 7, 99 + row * 7, 4, 4, ink);
    p.fillRect(88, 115, 31, 5, ink);
    p.drawRect(146, 93, 22, 34, ink);
    p.fillRect(146, 105, 22, 1, ink);
    p.fillRect(156, 93, 1, 12, ink);
    p.setTextSize(2);
    label(24, 146, !touch ? "No touchscreen" : view.connected ? "USB ready" : "Connect USB");
    p.setTextSize(1);
    if (!touch) {
      label(24, 176, "Touch is required for Start.");
      label(24, 192, "Press Backspace to leave.");
    } else if (!view.connected) {
      label(24, 176, "Use a USB data cable to a");
      label(24, 192, "computer or USB host phone.");
      label(24, 236, "Waiting for a host...");
    } else {
      label(24, 176, keyboard ? "Keyboard and trackpad" : "Trackpad only");
      label(24, 192, keyboard ? "US layout / Alt or Sym for digits" : "Keyboard unavailable");
      button(12, startY, 216, startHeight, "Start", true);
    }
    label(24, 284, "Only start on a trusted device.");
    label(24, 300, "Back stops sharing.");
    return;
  }

  label(91, 49, "USB active");
  button(stopX, headerY, stopWidth, headerHeight, "Stop", true);
  const char* labels[] = {"Shift", "Ctrl", "Alt", "Cmd"};
  for (int i = 0; i < 4; ++i)
    button(12 + i * modifierPitch, modifierY, modifierWidth, modifierHeight, labels[i],
           view.modifiers & modifierBits[i]);
  p.drawRect(12, padY, padWidth, padHeight, ink);
  p.setTextSize(2);
  label(53, 158, "Trackpad");
  p.setTextSize(1);
  label(61, 186, "Slide to move");
  label(64, 200, "Tap to click");
  label(34, 238, "Drag from Left to hold");
  p.drawRect(scrollX, padY, 228 - scrollX, padHeight, ink);
  for (int i = 0; i < 6; ++i) {
    p.fillRect(210 - i, 131 + i, 2 + i * 2, 1, ink);
    p.fillRect(210 - i, 249 - i, 2 + i * 2, 1, ink);
    p.setCursor(208, 161 + 10 * i);
    p.print("SCROLL"[i]);
  }
  button(12, buttonY, buttonWidth, buttonHeight, "Left", false);
  button(rightX, buttonY, buttonWidth, buttonHeight, "Right", false);
}
}  // namespace gadget
