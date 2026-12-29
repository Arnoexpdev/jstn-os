#pragma once
#include <cstdint>
#include <cstring>
#include <new>

namespace maps {
constexpr int width = 224, height = 144;
constexpr unsigned capacity = 20, pageSize = 4;
constexpr int mapX = 8, mapY = 92;
constexpr int mapButtonWidth = 40;
struct Point {
  int32_t x, y;  // WGS84 longitude, latitude in millionths of a degree.
};
inline bool valid(Point p) {
  return p.x >= -180000000 && p.x <= 180000000 && p.y >= -90000000 && p.y <= 90000000;
}
struct Fix {
  Point point{};
  uint32_t at = 0;
  uint8_t satellites = 0;
  bool valid = false, simulated = false;
};
struct Pin {
  Point point;
  uint32_t id;
  char name[28];
};
struct Book {
  uint32_t next = 1, count = 0;
  Pin pins[capacity]{};
};
struct Place {
  Point point;
  char name[40], kind[16];
};
enum class Job { none, browse, lookup, route };
enum class Status {
  idle,
  waiting,
  busy,
  ready,
  noMap,
  unavailable,
  damaged,
  outside,
  noRoad,
  noPath,
  limit
};
struct Request {
  Job job = Job::none;
  Point center{}, destination{};
  uint32_t serial = 0;
  int32_t zoom = 2;  // 1, 2, 4 or 8 metres per pixel
  char query[28]{};
  unsigned offset = 0;
};
struct Result {
  uint32_t serial = 0, date = 0, metres = 0, gap = 0, turnIn = 0;
  Status status = Status::idle;
  int8_t turn = 0;
  uint8_t count = 0;
  bool more = false, gate = false;
  char nearby[40]{};
  Place hits[pageSize]{};
  uint8_t pixels[width * height / 8]{};
};
template <class T>
inline void clear(T& value) {
  // Large snapshots must never be constructed as temporaries on the ESP stack.
  value.~T();
  new (&value) T();
}
enum class Screen { menu, search, saved, lookup, editor, remove, map, navigation };
enum class Action { none, load, save, remove, locate };
struct State {
  Book book;
  Screen screen = Screen::menu, origin = Screen::menu;
  Action action = Action::none;
  Request request;
  Result result;
  Fix fix;
  Point cursor{77593100, 12975800};
  Point target{};
  uint32_t tick = 0, lastRoute = 0;
  int scale = 2;
  unsigned row = 0, hit = 0, skip = 0;
  bool refreshing = false, connected = false, available = false, typing = false, editing = false,
       fresh = false, submit = false;
  char text[28]{}, label[28]{}, mapName[28]{};
  const char* message = nullptr;  // Literal strings only.
};
inline char lower(char c) {
  return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
}
inline bool prefix(const char* name, const char* query) {
  while (*query)
    if (lower(*name++) != lower(*query++)) return false;
  return true;
}
inline int match(const State& s, unsigned index) {
  for (unsigned i = 0; i < s.book.count; ++i)
    if (prefix(s.book.pins[i].name, s.text) && !index--) return int(i);
  return -1;
}
inline void request(State& s, Job job) {
  s.refreshing = false;
  s.request.job = job;
  ++s.request.serial;
  s.request.center = s.cursor;
  s.request.destination = s.target;
  s.request.zoom = s.scale;
  s.request.offset = s.skip;
  std::strcpy(s.request.query, s.text);
  s.submit = job != Job::none;
  s.result.status = s.submit ? Status::busy : Status::idle;
  s.message = nullptr;
}
inline void edit(State& s, Point p, int index = -1) {
  if (!s.available || (index < 0 && s.book.count == capacity)) {
    s.message = s.available ? "Saved places full" : "Pin storage unavailable";
    return;
  }
  s.origin = s.screen;
  s.target = p;
  s.editing = index >= 0;
  s.hit = index < 0 ? s.book.count : unsigned(index);
  std::strcpy(s.label, s.editing ? s.book.pins[index].name : "");
  s.screen = Screen::editor;
  s.message = nullptr;
}
inline void go(State& s, Screen screen) {
  request(s, Job::none);
  s.screen = screen;
  s.skip = s.row = 0;
  s.typing = false;
  s.text[0] = 0;
}
inline bool back(State& s) {
  s.message = nullptr;
  switch (s.screen) {
    case Screen::menu:
      return false;
    case Screen::editor:
      s.screen = s.origin;
      if (s.screen == Screen::map) request(s, Job::browse);
      break;
    case Screen::remove:
      s.screen = Screen::saved;
      break;
    case Screen::saved:
    case Screen::lookup:
      go(s, Screen::search);
      break;
    case Screen::navigation:
      if (s.origin == Screen::map) {
        s.cursor = s.target;
        s.screen = Screen::map;
        request(s, Job::browse);
      } else {
        go(s, Screen::saved);
      }
      break;
    default:
      go(s, Screen::menu);
  }
  return true;
}
inline void startRoute(State& s, Point destination, const char* name) {
  s.origin = s.screen;
  go(s, Screen::navigation);
  s.target = destination;
  std::strcpy(s.label, name);
  s.result.status = Status::waiting;
}
inline bool type(char* text, char c) {
  const auto n = std::strlen(text);
  if (c == '\b' && n)
    text[n - 1] = 0;
  else if (c >= 32 && c <= 126 && n < 27) {
    text[n] = c;
    text[n + 1] = 0;
  } else
    return false;
  return true;
}
inline bool key(State& s, char c) {
  const bool enter = c == '\n';
  s.message = nullptr;
  if (s.screen == Screen::editor) {
    if (!enter) return type(s.label, c);
    if (!s.label[std::strspn(s.label, " ")])
      s.message = "Enter a name";
    else
      s.action = Action::save;
  } else if (s.typing) {
    if (!enter) {
      if (!type(s.text, c)) return false;
      s.row = s.skip = 0;
      if (s.screen == Screen::lookup) request(s, Job::none);
    } else {
      s.typing = false;
      if (s.screen == Screen::lookup) {
        if (*s.text)
          request(s, Job::lookup);
        else {
          s.typing = true;
          s.message = "Type a name";
        }
      }
    }
  } else if (s.screen == Screen::menu || s.screen == Screen::search) {
    const bool menu = s.screen == Screen::menu;
    unsigned n = menu ? 3 : 2;
    if (c == 's' || c == 'w')
      s.row = (s.row + (c == 'w' ? n - 1 : 1)) % n;
    else if (!enter)
      return false;
    else if (!menu) {
      go(s, s.row == 0 ? Screen::saved : Screen::lookup);
      s.typing = s.screen == Screen::lookup;
    } else if (s.row == 0)
      go(s, Screen::search);
    else if (s.row == 1)
      s.action = Action::locate;
    else {
      go(s, Screen::map);
      s.mapName[0] = 0;
      if (s.fresh) s.cursor = s.fix.point;
      request(s, Job::browse);
    }
  } else if (s.screen == Screen::saved) {
    int index = match(s, s.row);
    if (c == 'f')
      s.typing = true;
    else if (index < 0)
      return false;
    else if (c == 'w' && s.row)
      --s.row;
    else if (c == 's' && match(s, s.row + 1) >= 0)
      ++s.row;
    else if (enter) {
      const auto& pin = s.book.pins[index];
      startRoute(s, pin.point, pin.name);
    } else if (c == 'r')
      edit(s, s.book.pins[index].point, index);
    else if (c == 'd') {
      s.hit = unsigned(index);
      s.screen = Screen::remove;
    } else
      return false;
  } else if (s.screen == Screen::remove) {
    if (!enter) return false;
    s.action = Action::remove;
  } else if (s.screen == Screen::lookup) {
    if (c == 'f') {
      s.typing = true;
      return true;
    }
    if (s.result.status != Status::ready || !s.result.count) return false;
    if (enter) {
      const auto& hit = s.result.hits[s.row];
      s.cursor = hit.point;
      std::memcpy(s.mapName, hit.name, sizeof(s.mapName) - 1);
      s.mapName[sizeof(s.mapName) - 1] = 0;
      go(s, Screen::map);
      request(s, Job::browse);
    } else if (c == 's' && s.row + 1 < s.result.count)
      ++s.row;
    else if (c == 'w' && s.row)
      --s.row;
    else if ((c == 's' && s.result.more) || (c == 'w' && s.skip)) {
      if (c == 's')
        s.skip += pageSize;
      else
        s.skip -= pageSize;
      s.row = 0;
      request(s, Job::lookup);
    } else
      return false;
  } else if (s.screen == Screen::map) {
    if (enter || c == 'n' || c == 'N') {
      if (s.result.status != Status::ready) {
        s.message = enter ? "Load a map to drop a pin" : "Load a map to navigate";
      } else if (enter) {
        edit(s, s.cursor);
      } else {
        // Freeze the mark before the service moves the route centre to GPS.
        startRoute(s, s.cursor, *s.mapName ? s.mapName : "Marked location");
      }
      return true;
    }
    const Point previous = s.cursor;
    const int32_t step = s.scale * 288;
    if (c == 'b')
      s.cursor = {77593100, 12975800};
    else if (c == 'a')
      s.cursor.x -= step;
    else if (c == 'd')
      s.cursor.x += step;
    else if (c == 'w')
      s.cursor.y += step;
    else if (c == 's')
      s.cursor.y -= step;
    else if (c == 'i' && s.scale > 1)
      s.scale /= 2;
    else if (c == 'o' && s.scale < 8)
      s.scale *= 2;
    else if (c == 'g') {
      if (!s.fresh) {
        s.message = "Wait for a fresh GPS fix";
        return true;
      }
      s.cursor = s.fix.point;
    } else
      return false;
    if (!valid(s.cursor)) s.cursor = {77593100, 12975800};
    if (previous.x != s.cursor.x || previous.y != s.cursor.y) s.mapName[0] = 0;
    request(s, Job::browse);
  } else
    return false;
  return true;
}
inline bool tap(State& s, int x, int y) {
  if (y < 72) return false;
  const bool list = s.screen == Screen::saved || s.screen == Screen::lookup;
  if (s.screen == Screen::menu || s.screen == Screen::search) {
    if (x < 12 || x >= 228 || y < 82 || (y - 82) % 45 >= 37) return false;
    const unsigned row = (y - 82) / 45;
    if (row >= (s.screen == Screen::menu ? 3u : 2u)) return false;
    s.row = row;
    return key(s, '\n');
  }
  if (list && y >= 78 && y < 108) {
    if (x >= 182 && s.typing) return key(s, '\n');
    s.typing = true;
    return true;
  }
  if (list && y >= 112 && y < 252) {
    unsigned row = (y - 112) / 35;
    if (s.screen == Screen::saved) {
      row += s.row / pageSize * pageSize;
      if (match(s, row) < 0) return false;
    } else if (s.result.status != Status::ready || row >= s.result.count)
      return false;
    s.row = row;
    s.typing = false;
    return key(s, '\n');
  }
  if (s.screen == Screen::map && x >= mapX && x < mapX + width && y >= mapY && y < mapY + height) {
    if (s.result.status == Status::outside) return key(s, 'b');
    if (s.result.status != Status::ready) return false;
    if (x != mapX + width / 2 || y != mapY + height / 2) s.mapName[0] = 0;
    s.cursor.x += (x - mapX - width / 2) * s.scale * 1000 / 108;
    s.cursor.y -= (y - mapY - height / 2) * s.scale * 1000 / 111;
    request(s, Job::browse);
    return true;
  }
  if (y < 266 || y >= 300) return false;
  if (list && !s.typing && (s.screen == Screen::saved || x < 120)) return key(s, "wsrd"[x / 60]);
  if (s.screen == Screen::map && x >= 0 && x < 6 * mapButtonWidth)
    return key(s, x >= 4 * mapButtonWidth ? 'n' : "oig\n"[x / mapButtonWidth]);
  if (s.screen == Screen::editor || s.screen == Screen::remove)
    return x >= 120 ? key(s, '\n') : back(s);
  if (s.screen == Screen::navigation) return back(s);
  return false;
}
}  // namespace maps
