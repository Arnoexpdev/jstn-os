#pragma once
#include "model.h"
#include <cstdio>

namespace maps {
namespace view {
constexpr int ink = 0, paper = 65535;
template <class C>
void text(C& p, int x, int y, const char* label) {
  p.setCursor(x, y);
  p.print(label);
}
template <class C>
void button(C& p, int x, int y, int w, int h, const char* label, bool focus = false,
            bool center = false) {
  if (focus)
    p.fillRect(x, y, w, h, ink);
  else
    p.drawRect(x, y, w, h, ink);
  p.setTextColor(focus ? paper : ink);
  int inset = center ? (w - 6 * int(std::strlen(label))) / 2 : 6;
  text(p, x + inset, y + (h - 8) / 2, label);
  p.setTextColor(ink);
}
inline void coords(char* buf, size_t n, Point pos, bool shortForm = false) {
  // Keep floating-point printf off the panel worker's small stack.
  long lat = pos.y, lon = pos.x;
  const char* ns = lat < 0 ? "-" : "";
  const char* ew = lon < 0 ? "-" : "";
  if (lat < 0) lat = -lat;
  if (lon < 0) lon = -lon;
  const int divisor = shortForm ? 100 : 1;
  std::snprintf(buf, n, shortForm ? "%s%ld.%04ld %s%ld.%04ld" : "%s%ld.%06ld, %s%ld.%06ld", ns,
                lat / 1000000, lat % 1000000 / divisor, ew, lon / 1000000, lon % 1000000 / divisor);
}
template <class C>
void savedMarkers(C& p, const State& s) {
  for (unsigned i = 0; i < s.book.count; ++i) {
    const auto pt = s.book.pins[i].point;
    const int x = 120 + int((int64_t(pt.x) - s.cursor.x) * 108 / (1000 * s.scale));
    const int y = 164 - int((int64_t(pt.y) - s.cursor.y) * 111 / (1000 * s.scale));
    if (x < mapX + 4 || x >= mapX + width - 4 || y < mapY + 9 || y >= mapY + height) continue;
    p.fillCircle(x, y - 5, 4, paper);
    p.fillCircle(x, y - 5, 3, ink);
    p.fillCircle(x, y - 5, 1, paper);
    p.fillRect(x, y - 2, 1, 3, ink);
  }
}
inline const char* notice(Status status) {
  switch (status) {
    case Status::waiting:
      return "Waiting for GPS...";
    case Status::busy:
      return "Reading map...";
    case Status::noMap:
      return "Need Bengaluru map on SD";
    case Status::unavailable:
      return "Use the Maps firmware profile";
    case Status::damaged:
      return "Map read failed - check SD";
    case Status::outside:
      return "Outside Bengaluru coverage";
    case Status::noRoad:
      return "No road within 100 m";
    case Status::noPath:
      return "No connected road route";
    case Status::limit:
      return "Too large - try a shorter trip";
    default:
      return "";
  }
}
template <class C>
void draw(C& p, const State& s) {
  char buf[56];
  const auto& r = s.result;
  const bool saved = s.screen == Screen::saved;
  using S = Screen;
  text(p, 160, 48, s.fresh ? (s.fix.simulated ? "SIM GPS" : "GPS FIX") : "NO FIX");
  if (s.screen == S::menu || s.screen == S::search) {
    const bool home = s.screen == S::menu;
    button(p, 12, 82, 216, 37, home ? "Search" : "Saved Places", s.row == 0);
    button(p, 12, 127, 216, 37, home ? "Save my location" : "Search map", s.row == 1);
    if (home) {
      button(p, 12, 172, 216, 37, "Browse / drop pin", s.row == 2);
      if (s.fresh) {
        coords(buf, sizeof(buf), s.fix.point);
        text(p, 12, 222, buf);
        std::snprintf(
            buf, sizeof(buf), "%u satellites  /  %lu s old", unsigned(s.fix.satellites),
            (unsigned long)((int32_t(s.tick - s.fix.at) > 0 ? (s.tick - s.fix.at) / 1000 : 0)));
        text(p, 12, 237, buf);
      } else
        text(p, 12, 224, s.connected ? "Waiting for satellite fix" : "GPS / SD need Maps firmware");
      text(p, 12, 266, "Bengaluru  /  (c) OpenStreetMap");
      text(p, 12, 279, "ODbL  openstreetmap.org/copyright");
    } else {
      text(p, 12, 198, "Saved pins work without the SD.");
      text(p, 12, 214, "Select a pin to start a route.");
    }
  } else if (saved || s.screen == S::lookup) {
    text(p, 118, 48, saved ? "Pins" : "Find");
    button(p, 8, 78, 174, 30, *s.text ? s.text : "Filter by name", s.typing);
    button(p, 182, 78, 50, 30, s.typing ? "OK" : "Find");
    bool display = saved || r.status == Status::ready;
    if (!display) text(p, 12, 145, s.typing ? "Type a prefix and press Enter" : notice(r.status));
    const unsigned first = saved ? s.row / pageSize * pageSize : 0;
    for (unsigned j = 0; display && j < pageSize; ++j) {
      const int i = saved ? match(s, first + j) : (j < r.count ? int(j) : -1);
      if (i < 0) {
        if (!j) text(p, 12, 147, !s.available && saved ? "Cannot load pins" : "No matching places");
        break;
      }
      int y = 112 + 35 * j;
      bool on = first + j == s.row && !s.typing;
      if (on)
        p.fillRect(8, y, 224, 34, ink);
      else
        p.drawRect(8, y, 224, 34, ink);
      p.setTextColor(on ? paper : ink);
      std::snprintf(buf, sizeof(buf), "%.34s", saved ? s.book.pins[i].name : r.hits[i].name);
      text(p, 14, y + 5, buf);
      if (saved)
        coords(buf, sizeof(buf), s.book.pins[i].point);
      else {
        char location[26];
        coords(location, sizeof(location), r.hits[i].point, true);
        std::snprintf(buf, sizeof(buf), "%.13s %s", r.hits[i].kind, location);
      }
      text(p, 14, y + 19, buf);
      p.setTextColor(ink);
    }
    if (!s.typing) {
      button(p, 2, 266, 56, 34, "Up");
      button(p, 62, 266, 56, 34, "Down");
      if (saved) {
        button(p, 122, 266, 56, 34, "Rename");
        button(p, 182, 266, 56, 34, "Delete");
      } else
        text(p, 126, 279, "Enter: view");
      if (!s.message) text(p, 8, 306, saved ? "F find  R rename  D delete" : "F find   W/S move");
    }
  } else if (s.screen == S::editor || s.screen == S::remove) {
    const bool del = s.screen == S::remove;
    text(p, 12, 90, del ? "Delete saved place?" : s.editing ? "Rename place" : "Name this pin");
    button(p, 12, 112, 216, 40, del ? s.book.pins[s.hit].name : s.label, !del);
    coords(buf, sizeof(buf), del ? s.book.pins[s.hit].point : s.target);
    text(p, 12, 174, buf);
    button(p, 8, 266, 104, 34, "Cancel");
    button(p, 122, 266, 110, 34, del ? "Delete" : "Save", true);
  } else {
    const bool nav = s.screen == S::navigation;
    if (!nav && *s.mapName) {
      text(p, 8, 76, s.mapName);
    } else if (!nav && r.status == Status::ready && r.nearby[0]) {
      std::snprintf(buf, sizeof(buf), "Near %.31s", r.nearby);
      text(p, 8, 76, buf);
    } else
      text(p, 8, 76, nav ? s.label : "Tap to centre   W/A/S/D to pan");
    p.drawRect(mapX - 1, mapY - 1, width + 2, height + 2, ink);
    if (r.status == Status::ready || s.refreshing) {
      for (int y = 0; y < height; ++y) {
        int start = -1;
        for (int x = 0; x <= width; ++x) {
          const bool black = x < width && (r.pixels[(y * width + x) / 8] & (128u >> (x % 8)));
          if (black && start < 0) start = x;
          if (!black && start >= 0) {
            p.drawFastHLine(mapX + start, mapY + y, x - start, ink);
            start = -1;
          }
        }
      }
      if (!nav) savedMarkers(p, s);
      p.fillRect(10, 94, 14, 14, paper);
      text(p, 14, 97, "N");
      p.fillCircle(120, 164, 6, paper);
      p.fillCircle(120, 164, 4, ink);
      p.fillCircle(120, 164, 1, paper);
      if (nav) {
        std::snprintf(buf, sizeof(buf), "%lu m road  %s %lu m", (unsigned long)r.metres,
                      r.turn < 0   ? "Left in"
                      : r.turn > 0 ? "Right in"
                                   : "End in",
                      (unsigned long)(r.turn ? r.turnIn : r.metres));
      } else
        coords(buf, sizeof(buf), s.cursor);
      text(p, 8, 246, buf);
      // Keep credit on the map, above both the controls and transient messages.
      text(p, 8, 256, "(c) OpenStreetMap contributors  ODbL");
    } else {
      text(p, 18, 150, notice(r.status));
      if (!nav && r.status == Status::outside) text(p, 18, 174, "Tap or B: centre Bengaluru");
    }
    if (nav) {
      if (r.status == Status::ready) {
        std::snprintf(buf, sizeof(buf), "Pin gap %lu m", (unsigned long)r.gap);
        text(p, 12, 279, buf);
      }
      if (s.refreshing) text(p, 12, 279, "Updating...");
      if (r.status == Status::ready && r.gate)
        text(p, 12, 304, "Approach via mapped park gate");
      else {
        coords(buf, sizeof(buf), s.target);
        text(p, 12, 304, buf);
      }
      button(p, 120, 266, 112, 34, "Stop");
    } else {
      constexpr int w = mapButtonWidth;
      button(p, 2, 266, w - 4, 34, "- (O)", false, true);
      button(p, w + 2, 266, w - 4, 34, "+ (I)", false, true);
      button(p, 2 * w + 2, 266, w - 4, 34, "GPS", false, true);
      button(p, 3 * w + 2, 266, w - 4, 34, "Pin", false, true);
      button(p, 4 * w + 2, 266, 2 * w - 4, 34, "Navigate (N)", r.status == Status::ready, true);
      if (r.status == Status::ready) {
        std::snprintf(buf, sizeof(buf), "BLR %lu  %d m/px", (unsigned long)r.date,
                      s.scale);
        text(p, 8, 307, buf);
      }
    }
  }
  if (s.message) {
    p.fillRect(0, 302, 240, 18, paper);
    text(p, 10, 306, s.message);
  }
}
}  // namespace view
}  // namespace maps
