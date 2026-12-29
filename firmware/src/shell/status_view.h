#pragma once
#include "status.h"
#include <stddef.h>

namespace shell {
namespace status_view {
constexpr uint16_t ink = 0, paper = 65535;

// One fill per horizontal run. A one-pixel clear margin keeps the bolt and
// slashes legible on top of already filled pixels on both monochrome canvases.
template<int width, class Canvas, size_t N>
void mask(Canvas& panel, int x, int y, const char (&bitmap)[N],
          uint16_t color = ink, int margin = 0) {
  static_assert((N - 1) % width == 0, "Incomplete icon row");
  for (const char* rows = bitmap; rows < bitmap + N - 1; rows += width, ++y) {
    int col = 0;
    while (col < width) {
      if (rows[col] != '#') { ++col; continue; }
      const int start = col;
      while (col < width && rows[col] == '#') ++col;
      panel.fillRect(x + start - margin, y - margin, col - start + margin * 2,
                     1 + margin * 2, color);
    }
  }
}

// Six bits per row, 0-9 and a dash. Widen the interior of the clock digits
// to 8 x 14 without thickening their two-pixel strokes.
template<class Canvas>
void digit(Canvas& panel, int x, int y, int value, bool clock, uint16_t color = ink) {
  static constexpr uint8_t glyphs[][10] = {
    {30,63,51,51,51,51,51,51,63,30},
    { 6,14,30, 6, 6, 6, 6, 6, 6, 6},
    {30,63, 3, 3, 7,14,28,56,63,63},
    {62,63, 3, 3,30,30, 3, 3,63,62},
    { 6,14,30,54,54,54,63,63, 6, 6},
    {63,63,48,48,62,63, 3, 3,63,62},
    {30,62,48,48,62,63,51,51,63,30},
    {63,63, 3, 6, 6,12,12,24,24,24},
    {30,63,51,51,30,30,51,51,63,30},
    {30,63,51,51,63,31, 3, 3,31,30},
    { 0, 0, 0, 0,30,30, 0, 0, 0, 0}
  };
  static constexpr uint8_t edges[] = {0,1,2,4,6,7,8};
  const auto& glyph = glyphs[value >= 0 && value <= 9 ? value : 10];
  for (int row = 0; row < 10; ++row) {
    const int height = clock && (row % 4 >= 2) ? 2 : 1;
    int col = 0;
    while (col < 6) {
      if (!(glyph[row] & (32 >> col))) { ++col; continue; }
      const int start = col;
      while (col < 6 && (glyph[row] & (32 >> col))) ++col;
      const int left = clock ? edges[start] : start;
      panel.fillRect(x + left, y, (clock ? edges[col] : col) - left, height, color);
    }
    y += height;
  }
}

template<class Canvas>
void slash(Canvas& panel, int x) {
  for (int i = 0; i < 15; ++i) panel.fillRect(x + i - 1, 7 + i, 4, 3, paper);
  for (int i = 0; i < 15; ++i) panel.fillRect(x + i, 8 + i, 2, 1, ink);
}

template<class Canvas>
void cellular(Canvas& panel, LinkState state, int level) {
  if (state == LinkState::unavailable) {
    panel.fillRect(109, 14, 11, 2, ink);
    return;
  }
  const bool known = state == LinkState::connected && level >= 0 && level <= 5;
  for (int i = 0; i < 5; ++i) {
    const bool active = state == LinkState::off || (known && i < level);
    const int h = active ? 4 + 3 * i : 2;
    panel.fillRect(105 + 4 * i, 23 - h, active ? 3 : 2, h, ink);
  }
  if (state == LinkState::off) {
    slash(panel, 107);
  } else if (state == LinkState::disconnected) {
    mask<9>(panel, 110, 8,
         "##.....##" ".##...##." "..##.##.." "...###..." "....#...."
         "...###..." "..##.##.." ".##...##." "##.....##");
  } else if (!known) {
    mask<7>(panel, 111, 8,
         ".#####." "##...##" ".....##" "....##." "...##.."
         "..##..." "..##..." "......." "..##..." "..##...");
  }
}

template<class Canvas>
void radioMark(Canvas& panel, LinkState state, int slashX, int badgeX) {
  if (state == LinkState::off) {
    slash(panel, slashX);
  } else if (state != LinkState::connected) {
    panel.fillRect(badgeX - 2, 15, 9, 9, paper);
    panel.setCursor(badgeX, 16);
    panel.print(state == LinkState::disconnected ? "X" : "?");
  }
}

constexpr char bluetoothIcon[] =
       ".....##...."
       ".....###..."
       ".....####.."
       "#....##.##."
       "##...##..##"
       ".##..##.##."
       "..##.####.."
       "...#####..."
       "....###...."
       "...#####..."
       "..##.####.."
       ".##..##.##."
       "##...##..##"
       "#....##.##."
       ".....####.."
       ".....###..."
       ".....##....";

template<class Canvas>
void radios(Canvas& panel, const StatusSnapshot& status) {
  // The Wi-Fi badge distinguishes association from radio power.
  mask<19>(panel, 130, 8,
       "......#######......"
       "...#############..."
       "..#####.....#####.."
       ".###...........###."
       "###....#####....###"
       ".#...#########...#."
       "...####.....####..."
       "....##.......##...."
       ".......#####......."
       "......#######......"
       ".......#...#......."
       "..................."
       "........###........"
       "........###........"
       ".........#.........");
  radioMark(panel, status.wifi, 132, 143);
  mask<11>(panel, 154, 7, bluetoothIcon);
  radioMark(panel, status.bluetooth, 152, 161);
}

template<class Canvas>
void battery(Canvas& panel, const StatusSnapshot& status) {
  const int pct = status.battery;
  const bool known = pct >= 0 && pct <= 100;
  const bool low = known && status.lowBattery;
  const uint16_t color = low ? paper : ink;
  const int digits = pct == 100 ? 3 : (known && pct < 10 ? 1 : 2);
  if (low) panel.fillRect(187 - 7 * digits, 8, 12 + 7 * digits, 14, ink);
  if (pct == 100) digit(panel, 168, 10, 1, false, color);
  if (digits >= 2) digit(panel, 175, 10, known ? pct / 10 % 10 : -1, false, color);
  digit(panel, 182, 10, known ? pct % 10 : -1, false, color);
  mask<8>(panel, 189, 10,
       "###....#" "#.#...##" "###..##." "....##.." "....##.."
       "...##..." "..##...." ".##..###" "##...#.#" "#....###", color);

  panel.fillRect(202, 8, 23, 14, ink);
  panel.fillRect(201, 9, 25, 12, ink);
  panel.fillRect(203, 10, 21, 10, paper);
  panel.fillRect(226, 12, 2, 6, ink);
  if (known && pct > 0) {
    // Reserve empty and completely filled for exactly 0 and 100 percent.
    int width = (pct * 19 + 50) / 100;
    if (width == 0) width = 1;
    if (width == 19 && pct < 100) width = 18;
    panel.fillRect(204, 11, width, 8, ink);
  }
  if (status.charge == ChargeState::charging) {
    static constexpr char bolt[] =
        ".......###." "......###.." ".....###..." "....####..." "...####...."
        "..####....." ".##########" "##########." "....#####.." "....####..."
        "...####...." "...###....." "..###......" ".###......." ".##........";
    mask<11>(panel, 208, 7, bolt, paper, 1);
    mask<11>(panel, 208, 7, bolt);
  } else if (!known) {
    panel.setCursor(211, 11);
    panel.print("?");
  }
}

template<class Canvas>
void envelope(Canvas& panel, int x, int y) {
  panel.fillRect(x, y, 16, 12, ink);
  panel.fillRect(x + 2, y + 2, 12, 8, paper);
  for (int i = 0; i < 6; ++i) {
    panel.fillRect(x + 2 + i, y + 2 + i * 4 / 5, 1, 2, ink);
    panel.fillRect(x + 13 - i, y + 2 + i * 4 / 5, 1, 2, ink);
  }
}

template<class Canvas>
void draw(Canvas& panel, const StatusSnapshot& status) {
  panel.setTextSize(1);
  digit(panel, 12, 8, status.time[0] - '0', true);
  digit(panel, 22, 8, status.time[1] - '0', true);
  panel.fillRect(32, 11, 2, 2, ink);
  panel.fillRect(32, 17, 2, 2, ink);
  digit(panel, 36, 8, status.time[3] - '0', true);
  digit(panel, 46, 8, status.time[4] - '0', true);
  if (status.unreadMessages) envelope(panel, 61, 9);
  if (status.fixture) {
    panel.setCursor(79, 11);
    panel.print("DEMO");
  }
  if (status.mobileData && !status.fixture) {
    panel.setCursor(82, 11);
    panel.print("LTE");
  }
  cellular(panel, status.cellular, status.signal);
  radios(panel, status);
  battery(panel, status);
  panel.drawFastHLine(12, 30, 216, ink);
}
}
}
