#pragma once
#include "model.h"
#include "../shell/status_view.h"
#include <cstdio>

namespace online {
namespace wifi {
using shell::status_view::ink;
using shell::status_view::paper;
using shell::status_view::mask;

template<class Canvas>
class View {
  Canvas& p;
  const Model& m;

  void text(int x, int y, const char* s, int scale = 1) {
    p.setCursor(x, y);
    p.setTextSize(scale);
    p.print(s);
    p.setTextSize(1);
  }
  void center(int y, const char* label, int scale = 1) {
    text(120 - int(std::strlen(label))*3*scale, y, label, scale);
  }
  void right(int y, const char* label) {
    text(226 - int(std::strlen(label))*6, y, label);
  }
  void slab(int x, int y, int w, int h, uint16_t c) {
    p.fillRect(x+3, y, w-6, h, c);
    p.fillRect(x, y+3, w, h-6, c);
    p.fillRect(x+1, y+1, w-2, h-2, c);
  }
  void button(int x, int y, int w, int h, const char* label, bool selected) {
    slab(x, y, w, h, ink);
    if (!selected) slab(x+1, y+1, w-2, h-2, paper);
    p.setTextColor(selected ? paper : ink);
    text(x + (w - 6*int(std::strlen(label)))/2, y + (h-8)/2, label);
    p.setTextColor(ink);
  }
  void waves(int x, int y, unsigned level, uint16_t c) {
    if (level && level < 4)
      mask<19>(p, x, y, ".......#.#.#......." "....#.........#...." "..#.............#.."
                        "..................." "#.................#", c);
    if (level >= 4)
      mask<19>(p, x, y, "......#######......" "...#############..." "..####.......####.."
                        ".###...........###." "##...............##", c);
    if (level && level < 3)
      mask<13>(p, x+3, y+5, "....#.#.#...." "..#.......#.." "............." "#...........#", c);
    if (level >= 3)
      mask<13>(p, x+3, y+5, "....#####...." "..#########.." ".###.....###." "##.........##", c);
    if (level == 1)
      mask<7>(p, x+6, y+10, "...#..." "......." "#.....#", c);
    if (level >= 2)
      mask<7>(p, x+6, y+10, "..###.." ".#####." "##...##", c);
    if (level) p.fillCircle(x+9, y+16, 1, c);
    else mask<13>(p, x+3, y+2, "#############" "##.........##" "##.........##"
                                "##.........##" "##.........##" "##.........##"
                                "##.........##" "##.........##" "##.........##"
                                "##....#....##" "##...###...##" "##..##.##..##"
                                "##.##...##.##" "####.....####" "###.......###", c);
  }
  void identity() {
    const auto& n = m.network[m.editing];
    if (std::strlen(n.name) > 27) center(84, n.name);
    else {
      waves(14, 78, strength(n.rssi), ink);
      const bool large = std::strlen(n.name) <= 15;
      text(44, large ? 80 : 84, n.name, large ? 2 : 1);
    }
  }
  void power() {
    if (!m.focus) slab(160, 36, 68, 32, ink);
    const auto c = m.focus ? ink : paper;
    const auto bg = m.focus ? paper : ink;
    p.setTextColor(c);
    text(m.wifiOn ? 171 : 165, 48, m.wifiOn ? "On" : "Off");
    p.setTextColor(ink);
    for (int i = 0; i < 2; ++i) {
      const auto color = i ? bg : c;
      p.fillCircle(198, 52, 9-2*i, color);
      p.fillCircle(211, 52, 9-2*i, color);
      p.fillRect(198, 43+2*i, 13, 19-4*i, color);
    }
    p.fillCircle(m.wifiOn ? 211 : 198, 52, 5, c);
  }
  void network(unsigned i, int y) {
    const auto& n = m.network[i];
    const bool selected = m.focus == i + 1;
    const auto c = selected ? paper : ink;
    if (selected) slab(12, y, 216, pitch-1, ink);
    else p.drawFastHLine(47, y+pitch-1, 177, ink);
    p.setTextColor(c);
    waves(20, y+12, strength(n.rssi), c);
    char name[26];
    const size_t length = std::strlen(n.name);
    if (length > 25)
      std::snprintf(name, sizeof name, "%.16s...%s", n.name, n.name+length-6);
    else std::strcpy(name, n.name);
    const bool large = length <= 12;
    text(48, y+(large ? 6 : 9), name, large ? 2 : 1);
    const bool connected = m.current(i);
    text(48, y+27, connected ? "Connected" :
         n.security == Security::unsupported ? "Unsupported security" :
         !n.rssi ? "Saved, not in range" : n.saved ? "Saved" :
         n.security == Security::open ? "Open" : "Secured");
    if (connected) {
      mask<13>(p, 204, y+16, "...........##" "..........###" ".........###."
           "........###.." "##.....###..." "###...###...." ".###.###....."
           "..#####......" "...###......." "....#........", c);
    } else if (n.security != Security::open) {
      mask<11>(p, 205, y+14, "...#####..." "..#######.." ".##.....##."
           ".##.....##." ".##.....##." "###########" "###########"
           "#####.#####" "####...####" "#####.#####" "###########" "###########", c);
    }
    p.setTextColor(ink);
  }
  void list() {
    center(45, "Wi-Fi", 2);
    power();
    if (m.notice) text(12, 78, m.notice);
    if (m.wifiOn && *m.connecting) {
      waves(110, 120, 4, ink);
      center(155, "Connecting...", 2);
      center(184, m.connecting);
      button(12, footerY, 216, 34, "Cancel", m.focus == 1);
      return;
    }
    if (!m.wifiOn || m.scanning || !m.networks) {
      waves(110, 120, 4, ink);
      if (!m.wifiOn) for (int i = 0; i < 20; ++i) p.fillRect(109+i, 119+i, 2, 2, ink);
      center(155, !m.wifiOn ? "Wi-Fi is off" : m.scanning ? "Scanning..." : "No networks", 2);
      center(184, !m.wifiOn ? "Switch on to find networks." : m.scanning ?
              "Looking for 2.4 GHz networks" : "Check your router and scan again.");
      if (!m.wifiOn || m.scanning) return;
    } else {
      if (!m.notice) {
        text(12, 78, "Networks");
        right(78, "2.4 GHz");
      }
      const unsigned start = m.firstNetwork();
      for (unsigned i = start; i < m.networks && i < start + perPage; ++i)
        network(i, listY + (i-start)*pitch);
      if (m.networks > perPage) {
        char pages[16];
        std::snprintf(pages, sizeof pages, "%u/%u", start/perPage+1, (m.networks+perPage-1)/perPage);
        text(160, footerY+13, pages);
        if (start) button(111, footerY, 36, 34, "<", false);
        if (start+perPage < m.networks) button(192, footerY, 36, 34, ">", false);
      }
    }
    button(12, footerY, 80, 34, "Rescan", m.focus == m.networks+1);
  }
  void password() {
    const auto& f = m.password;
    text(12, 113, m.network[m.editing].saved ? "New password" : "Password");
    char count[12];
    std::snprintf(count, sizeof count, "%u/63", f.size);
    text(102, 113, count);
    mask<15>(p, 168, 112, ".....#####....." "...##.....##..." "..#...###...#.."
        ".#...#####...#." "#....#####....#" ".#...#####...#." "..#...###...#.."
        "...##.....##..." ".....#####.....");
    text(192, 113, f.visible ? "Hide" : "Show");
    slab(12, fieldY, 216, 42, ink);
    slab(14, fieldY+2, 212, 38, paper);
    if (!f.size) text(fieldTextX+5, fieldY+17, "Type password");
    const int scale = f.scale();
    p.setTextSize(scale);
    for (unsigned i = 0; i < f.size; ++i) {
      const int x = fieldTextX + 6*scale*(i%columns), y = f.lineY()+16*(i/columns);
      if (f.visible) { p.setCursor(x, y); p.print(f.preview[i]); }
      else p.fillCircle(x+2*scale, y+3*scale, scale, ink);
    }
    p.setTextSize(1);
    p.fillRect(fieldTextX - scale + (f.cursor%columns)*6*scale,
               f.lineY()-2+(f.cursor/columns)*16, scale, 8*scale+4, ink);
    text(12, 181, m.notice ? m.notice : f.valid() ? "Enter to connect" : "8 to 63 characters");
    if (f.symbols) {
      for (int i = 0; i < 16; ++i) {
        const int x = 12 + i%8*27, y = padY + i/8*36;
        char symbol[] = {extraSymbols[i], 0};
        p.drawRect(x, y, 26, 35, ink);
        text(x+7, y+10, symbol, 2);
      }
    } else {
      button(12, toolsY, 100, 36, f.caps ? "Caps on" : "Caps off", f.caps);
      button(120, toolsY, 108, 36, "Symbols", false);
      center(253, "Hold Alt for numbers and symbols");
    }
    button(12, footerY, 94, 34, f.symbols ? "Done" : "Cancel", false);
    button(114, footerY, 114, 34, "Connect", f.valid());
  }
  void details() {
    const auto& n = m.network[m.editing];
    if (m.screen == Screen::forget) {
      text(12, 132, "Remove this saved network?");
      if (m.current(m.editing)) text(12, 154, "Wi-Fi will disconnect.");
      if (n.security == Security::personal) text(12, 180, "Joining again needs a password.");
      if (m.notice) text(12, 247, m.notice);
      button(12, footerY, 94, 34, "Cancel", !m.focus);
      button(114, footerY, 114, 34, "Forget", m.focus);
      return;
    }
    text(12, 112, "Status");
    right(112, m.current(m.editing) ? "Connected" : !n.rssi ? "Not in range" :
          n.saved ? "Saved" : "Available");
    text(12, 132, "Signal");
    right(132, signal(n.rssi));
    text(12, 152, "Security");
    right(152, security(n.security));
    if (m.notice) text(12, 171, m.notice);
    else if (n.security == Security::open) text(12, 171, "Open network. No encryption.");
    NetworkOption options[3];
    const unsigned count = networkOptions(m, options);
    for (unsigned i = 0; i < count; ++i) {
      const auto item = options[i];
      button(12, actionY + i*41, 216, 35,
             item == NetworkOption::connect ? "Connect" : item == NetworkOption::back ? "Back" :
             item == NetworkOption::edit ? "Change password" : "Forget network", m.focus == i);
    }
  }
 public:
  View(Canvas& panel, const Model& model) : p(panel), m(model) {}
  void draw() {
    text(12, 48, "< Back");
    p.drawFastHLine(12, 71, 216, ink);
    if (m.screen == Screen::wifi) { list(); return; }
    text(79, 45, m.screen == Screen::forget ? "Forget?" :
         m.screen == Screen::password ? "Join Wi-Fi" : "Network", 2);
    identity();
    if (m.screen == Screen::password) password();
    else details();
  }
};
}
}
