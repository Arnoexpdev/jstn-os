#pragma once
#include "shell.h"
#include "status_view.h"
#include <cstring>

namespace shell {
namespace call_view {
using status_view::ink;
using status_view::paper;
using cellular::PhoneOverlay;
using cellular::PhoneAction;

template<class Canvas>
void text(Canvas& panel, const char* value, int x, int y, int scale = 1, uint16_t color = ink) {
  const int width = (6 * static_cast<int>(std::strlen(value)) - 1) * scale;
  panel.setTextColor(color);
  panel.setTextSize(scale);
  panel.setCursor(x - width / 2, y);
  panel.print(value);
}

inline const char* title(PhoneOverlay overlay, PhoneAction command) {
  if (command == PhoneAction::answer) return "ANSWERING...";
  if (command == PhoneAction::reject) return "DECLINING...";
  if (command == PhoneAction::hangup) return "ENDING CALL...";
  if (overlay == PhoneOverlay::ringing) return "INCOMING CALL";
  if (overlay == PhoneOverlay::dialing) return "DIALING";
  return overlay == PhoneOverlay::held ? "ON HOLD" : "IN CALL";
}

// Integer scan lines keep the same contour on both 1-bit canvases.
inline int span(int r, int dy) {
  int dx = r;
  while (dx * dx + dy * dy > r * r) --dx;
  return dx;
}

template<class Canvas>
void disc(Canvas& panel, int x, int y, int r, uint16_t color) {
  for (int j = -r; j <= r; ++j) {
    const int dx = span(r, j);
    panel.drawFastHLine(x - dx, y + j, 2 * dx + 1, color);
  }
}

template<class Canvas>
void lock(Canvas& panel, int y, int scale, uint16_t color, uint16_t background) {
  disc(panel, 120, y - 2 * scale, 5 * scale, color);
  disc(panel, 120, y - 2 * scale, 3 * scale, background);
  panel.fillRect(120 - 7 * scale, y - 2 * scale, 14 * scale, 10 * scale, color);
  panel.fillRect(120 - scale, y + scale, 2 * scale, 4 * scale, background);
}

template<class Canvas>
void avatar(Canvas& panel, const cellular::PhoneState& phone, const char* name) {
  disc(panel, 120, 111, 37, ink);
  if (name) {
    char initials[3]{};
    for (const char* p = name; *p; ++p) {
      if (*p != ' ' && (p == name || p[-1] == ' '))
        initials[initials[0] ? 1 : 0] = *p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p;
    }
    text(panel, initials, 120, 97, 4, paper);
  } else if (phone.withheld()) {
    lock(panel, 111, 2, paper, ink);
  } else if (phone.peer()[0]) {
    disc(panel, 120, 102, 10, paper);
    for (int j = 0; j < 14; ++j) {
      const int dx = span(18, 18 - j);
      panel.drawFastHLine(120 - dx, 115 + j, 2 * dx + 1, paper);
    }
  } else {
    text(panel, "?", 120, 97, 4, paper);
  }
  if (phone.waiting() != PhoneAction::none) return;
  if (phone.overlay() == PhoneOverlay::ringing) {
    for (int r = 18; r <= 26; r += 8) {
      const int extent = 2 * r / 3;
      for (int j = -extent; j <= extent; ++j) {
        int dx = span(r, j);
        if (r * r - j * j - dx * dx > dx) ++dx;
        panel.drawFastHLine(92 - dx, 111 + j, 3, ink);
        panel.drawFastHLine(146 + dx, 111 + j, 3, ink);
      }
    }
  } else if (phone.overlay() == PhoneOverlay::active || phone.overlay() == PhoneOverlay::held) {
    disc(panel, 150, 137, 13, paper);
    disc(panel, 150, 137, 11, ink);
    if (phone.overlay() == PhoneOverlay::held) {
      panel.fillRect(145, 132, 3, 10, paper);
      panel.fillRect(152, 132, 3, 10, paper);
    } else {
      constexpr int heights[] = {4, 9, 14, 8, 4};
      for (int i = 0; i < 5; ++i)
        panel.fillRect(143 + 3 * i, 137 - heights[i] / 2, 2, heights[i], paper);
    }
  }
}

template<class Canvas>
void identity(Canvas& panel, const char* label) {
  while (*label == ' ') ++label;
  const size_t length = std::strlen(label);
  if (length <= 12) return text(panel, label, 120, 164, 3);
  if (length <= 18) return text(panel, label, 120, 167, 2);
  // Prefer the last word break that fits both lines. Never truncate a number.
  static_assert(contacts::nameCapacity <= 37 && cellular::phoneNumberCapacity <= 37,
                "Two 18-character rows must fit the complete identity");
  size_t split = 18;
  while (split && length - split <= 19 && label[split] != ' ') --split;
  if (!split || label[split] != ' ') split = 18;
  char first[19]{};
  std::memcpy(first, label, split);
  text(panel, first, 120, 158, 2);
  while (label[split] == ' ') ++split;
  text(panel, label + split, 120, 178, 2);
}

template<class Canvas>
void ringButtons(Canvas& panel) {
  panel.fillRect(acceptX, callButtonY, callButtonWidth, callButtonHeight, ink);
  panel.fillRect(declineX, callButtonY, callButtonWidth, callButtonHeight, ink);
  panel.fillRect(declineX + 2, callButtonY + 2, callButtonWidth - 4, callButtonHeight - 4, paper);
  status_view::mask<22>(panel, 52, 225,
      "..#####..............."
      ".#######.............."
      "########.............."
      "#########............."
      "#########............."
      "#########............."
      ".#######.............."
      ".######..............."
      ".######..............."
      "..#####..............."
      "..######.............."
      "...######............."
      "....######............"
      ".....######....###...."
      "......######..######.."
      ".......##############."
      "........##############"
      ".........#############"
      "...........###########"
      ".............#########"
      "...............######."
      ".................###..", paper);
  status_view::mask<30>(panel, 162, 231,
      ".........############........."
      "......##################......"
      "....######################...."
      "...########################..."
      "..########..........########.."
      ".########............########."
      ".########............########."
      "########..............########"
      "########..............########"
      "#######................#######"
      ".####....................####.");
  text(panel, "Accept", 63, 258, 2, paper);
  text(panel, "Decline", 177, 258, 2);
  text(panel, "Enter", 63, 296);
  text(panel, "Backspace", 177, 296);
}

template<class Canvas>
void draw(Canvas& panel, const State& state) {
  const auto& phone = state.phone;
  const auto overlay = phone.overlay();
  const char* heading = title(overlay, phone.waiting());
  int x = 120 - (7 * static_cast<int>(std::strlen(heading)) - 2) / 2;
  panel.setTextColor(ink);
  panel.setTextSize(1);
  for (; *heading; ++heading, x += 7) {
    panel.setCursor(x, 48);
    panel.print(*heading);
  }
  const char* name = callerName(state);
  avatar(panel, phone, name);
  identity(panel, name ? name : phone.withheld() ? "Private number" :
                  phone.peer()[0] ? phone.peer() : "Unknown caller");
  if (state.phoneFeedback) text(panel, state.phoneFeedback, 120, 201);
  if (overlay == PhoneOverlay::ringing && phone.waiting() == PhoneAction::none) {
    ringButtons(panel);
  } else {
    panel.drawFastHLine(rowInset, callButtonY, rowWidth, ink);
    lock(panel, 236, 1, ink, paper);
    text(panel, "Touch locked", 120, 255, 2);
    text(panel, phone.waiting() != PhoneAction::none ? "Waiting for network" :
                overlay == PhoneOverlay::dialing ? "Backspace to cancel" : "Backspace to hang up",
         120, 288);
  }
}
}
}
