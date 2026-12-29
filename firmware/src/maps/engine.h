#pragma once
#include "model.h"
#include <cmath>
#include <cstdio>

namespace maps {
// All I/O, graph storage and route search live outside the main loop and renderer.
struct Source {
  virtual bool read(uint32_t block, uint8_t* bytes) = 0;
  virtual bool cancelled() = 0;
  virtual ~Source() = default;
};
inline unsigned distance(Point a, Point b) {
  const double dx = (double(a.x) - b.x) * 0.108, dy = (double(a.y) - b.y) * 0.111;
  return unsigned(std::sqrt(dx * dx + dy * dy));
}
inline uint32_t checksum(const uint8_t* p, unsigned size) {
  uint32_t sum = ~0u;
  while (size--) {
    sum ^= *p++;
    for (int n = 0; n < 8; ++n) sum = (sum >> 1) ^ (0xedb88320u & (0u - (sum & 1u)));
  }
  return ~sum;
}

namespace data {
struct Header {
  char magic[8];
  uint32_t date;
  int32_t west, south, east, north;
  uint32_t cols, rows, nodes, edges, rules, strokes, names, vertices;
};
struct Cell {
  uint32_t first, line, vertex;
};
struct Node {
  Point p;
  uint32_t edge, rule;
  uint16_t count, limits;
};
struct Arc {
  uint32_t to, road, length;
};
struct Rule {
  uint32_t from, to, only;
};
struct Stroke {
  Point a, b;
  uint32_t style;
};
struct Vertex {
  Point point;
  uint32_t flags;
};
static_assert(sizeof(Header) == 60 && sizeof(Cell) == 12 && sizeof(Vertex) == 12 &&
                  sizeof(Node) == 20 && sizeof(Stroke) == 20 && sizeof(Place) == 64 &&
                  sizeof(Arc) == 12 && sizeof(Rule) == 12,
              "Map layout");
struct Visit {
  uint32_t id, road, cost, estimate, parent, position;
};
constexpr unsigned slots = 131072, pages = 192, none = 0xffffffffu;
struct Memory {
  Visit visits[slots];
  uint32_t heap[slots];
  uint8_t cache[pages][4096];
  Point path[4096];
};
}  // namespace data

class Engine {
  using Node = data::Node;
  using Visit = data::Visit;
  static constexpr uint32_t none = data::none;
  data::Memory& m;
  Source& source;
  data::Header h{};
  uint32_t tag[data::pages]{};
  uint32_t nodes = 0, edges = 0, rules = 0, strokes = 0, names = 0;
  unsigned queued = 0, used = 0, length = 0;
  bool failed = false;

  template <class T>
  bool get(uint32_t base, unsigned index, T& out) {
    uint32_t at = base + sizeof(T) * index;
    auto* dest = reinterpret_cast<uint8_t*>(&out);
    for (unsigned left = sizeof(T); left;) {
      const unsigned page = at / 4092, off = at % 4092, line = page % data::pages;
      auto* bytes = m.cache[line];
      if (tag[line] != page + 1) {
        tag[line] = 0;
        uint32_t sum;
        if (source.cancelled() || !source.read(page, bytes)) {
          failed = true;
          return false;
        }
        std::memcpy(&sum, bytes + 4092, 4);
        if (checksum(bytes, 4092) != sum) {
          failed = true;
          return false;
        }
        tag[line] = page + 1;
      }
      const unsigned n = left < 4092 - off ? left : 4092 - off;
      std::memcpy(dest, bytes + off, n);
      dest += n;
      at += n;
      left -= n;
    }
    return true;
  }

  bool header() {
    if (!get(0, 0, h) || std::memcmp(h.magic, "ATLMAP02", 8) || !h.cols || h.cols > 200 ||
        !h.rows || h.rows > 200 || h.west < 70000000 || h.east > 85000000 || h.south < 11500000 ||
        h.north > 14500000 || int64_t(h.east) - h.west != 5000 * h.cols ||
        int64_t(h.north) - h.south != 5000 * h.rows || h.nodes > 4000000 || h.edges > 10000000 ||
        h.rules > 1000000 || h.strokes > 10000000 || h.names > 2000000 || h.vertices > 5000000)
      return false;
    nodes = sizeof(h) + (h.cols * h.rows + 1) * sizeof(data::Cell);
    edges = nodes + h.nodes * sizeof(Node);
    rules = edges + h.edges * sizeof(data::Arc);
    strokes = rules + h.rules * sizeof(data::Rule);
    names = strokes + h.strokes * sizeof(data::Stroke);
    return true;
  }
  bool contains(Point p) const {
    return p.x >= h.west && p.x < h.east && p.y >= h.south && p.y < h.north;
  }
  bool node(unsigned i, Node& n) {
    if (i >= h.nodes || !get(nodes, i, n) || !contains(n.p) || n.edge > h.edges ||
        n.rule > h.rules || n.count > h.edges - n.edge || n.limits > h.rules - n.rule) {
      failed = true;
      return false;
    }
    return true;
  }
  template <class F>
  bool area(Point p, int radius, F action) {
    int x0 = (p.x - h.west - radius) / 5000, y0 = (p.y - h.south - radius) / 5000;
    for (int y = y0 < 0 ? 0 : y0; y < int(h.rows) && y <= (p.y - h.south + radius) / 5000; ++y) {
      for (int x = x0 < 0 ? 0 : x0; x < int(h.cols) && x <= (p.x - h.west + radius) / 5000; ++x) {
        unsigned i = y * h.cols + x;
        data::Cell a, b;
        if (!get(sizeof(h), i, a) || !get(sizeof(h), i + 1, b) || b.first > h.nodes ||
            b.line > h.strokes || b.vertex > h.vertices || b.vertex < a.vertex ||
            b.first < a.first || b.line < a.line || !action(a, b))
          return false;
      }
    }
    return true;
  }
  bool nearest(Point p, unsigned& best) {
    unsigned gap = 101;
    best = none;
    return area(p, 950, [&](data::Cell a, data::Cell b) {
      for (unsigned i = a.first; i < b.first; ++i) {
        Node n;
        if (!node(i, n)) return false;
        const auto d = distance(n.p, p);
        if (d < gap) {
          best = i;
          gap = d;
        }
      }
      return true;
    });
  }
  bool allowed(const Node& n, unsigned from, unsigned to) {
    if (!from) return true;
    bool only = false, allowedExit = false;
    for (unsigned i = 0; i < n.limits; ++i) {
      data::Rule r;
      if (!get(rules, n.rule + i, r)) return false;
      if (r.from != from) continue;
      if (r.only) {
        only = true;
        allowedExit |= r.to == to;
      } else if (r.to == to)
        return false;
    }
    return !only || allowedExit;
  }

  // Indexed min-heap, one live entry per (junction, incoming restricted way).
  uint32_t find(unsigned id, unsigned road) {
    unsigned k = (id * 2654435761u ^ road * 16777619u) % data::slots;
    while (m.visits[k].id != none && (m.visits[k].id != id || m.visits[k].road != road))
      k = (k + 1) % data::slots;
    return k;
  }
  void put(unsigned pos, unsigned k) {
    m.heap[pos] = k;
    m.visits[k].position = pos;
  }
  unsigned score(unsigned pos) const { return m.visits[m.heap[pos]].estimate; }
  void push(unsigned k, unsigned pos) {
    while (pos && score((pos - 1) / 2) > m.visits[k].estimate) {
      put(pos, m.heap[(pos - 1) / 2]);
      pos = (pos - 1) / 2;
    }
    put(pos, k);
  }
  unsigned pop() {
    unsigned k = m.heap[0], tail = m.heap[--queued], pos = 0;
    m.visits[k].position = none;
    while (2 * pos + 1 < queued) {
      unsigned child = 2 * pos + 1;
      if (child + 1 < queued && score(child + 1) < score(child)) ++child;
      if (score(child) >= m.visits[tail].estimate) break;
      put(pos, m.heap[child]);
      pos = child;
    }
    if (queued) put(pos, tail);
    return k;
  }
  // Odd/even ray crossing. Only mapped gates of a containing park qualify.
  bool approach(Point pin, Point& end, bool& gate) {
    end = pin;
    return area(pin, 0, [&](data::Cell a, data::Cell b) {
      bool inside = false;
      unsigned gap = none;
      Point previous{}, closest{};
      for (unsigned i = a.vertex; i < b.vertex; ++i) {
        data::Vertex v;
        if (!get(names + h.names * sizeof(Place), i, v) || !contains(v.point)) return false;
        const Point p = v.point;
        if (previous.y && (p.y > pin.y) != (previous.y > pin.y) &&
            pin.x < p.x + double(previous.x - p.x) * (pin.y - p.y) / (previous.y - p.y))
          inside = !inside;
        const auto d = distance(p, pin);
        if ((v.flags & 1) && d < gap) {
          closest = p;
          gap = d;
        }
        previous = p;
        if (v.flags & 2) {
          if (inside && gap != none) {
            end = closest;
            gate = true;
            return true;
          }
          inside = false;
          previous = {};
          gap = none;
        }
      }
      return true;
    });
  }

  Status search(const Request& q, Result& r) {
    unsigned from, to;
    Point end;
    if (!approach(q.destination, end, r.gate) || !nearest(q.center, from) || !nearest(end, to))
      return Status::damaged;
    if (from == none || to == none) return Status::noRoad;
    Node goal;
    if (!node(to, goal)) return Status::damaged;
    r.gap = distance(goal.p, q.destination);
    std::memset(m.visits, 0xff, sizeof(m.visits));
    queued = used = 1;
    unsigned root = find(from, 0);
    m.visits[root] = {from, 0, 0, 0, none, 0};
    put(0, root);
    while (queued) {
      if (source.cancelled()) return Status::idle;
      unsigned k = pop();
      const auto& v = m.visits[k];
      if (v.id == to) {
        // Keep reverse order to avoid a second route buffer.
        while (k != none) {
          Node n;
          if (length >= 4096) return Status::limit;
          if (!node(m.visits[k].id, n)) return Status::damaged;
          m.path[length++] = n.p;
          k = m.visits[k].parent;
        }
        r.metres = v.cost;
        return Status::ready;
      }
      Node n;
      if (!node(v.id, n)) return Status::damaged;
      for (unsigned i = 0; i < n.count; ++i) {
        data::Arc arc;
        if (!get(edges, n.edge + i, arc) || !arc.length || arc.length > 200000 || !arc.road)
          return Status::damaged;
        if (!allowed(n, v.road, arc.road)) {
          if (failed) return Status::damaged;
          continue;
        }
        Node next;
        if (!node(arc.to, next)) return Status::damaged;
        const auto road = next.limits ? arc.road : 0u;
        unsigned j = find(arc.to, road);
        auto& w = m.visits[j];
        unsigned cost = v.cost + arc.length;
        if (cost > 1000000 || cost >= w.cost) continue;
        if (w.id == none && ++used > data::slots * 3 / 4) return Status::limit;
        // Weighted A* trades optimality for a bounded footprint on long city trips.
        const auto pos = w.position == none ? queued++ : w.position;
        w = {arc.to, road, cost, cost + distance(next.p, goal.p) * 2, k, pos};
        push(j, pos);
      }
    }
    return Status::noPath;
  }
  static void line(Result& r, const Request& q, Point a, Point b, int thickness, bool ink = true,
                   int dash = 0) {
    int x = width / 2 + (a.x - q.center.x) * 108 / (1000 * q.zoom);
    int y = height / 2 - (a.y - q.center.y) * 111 / (1000 * q.zoom);
    int x1 = width / 2 + (b.x - q.center.x) * 108 / (1000 * q.zoom);
    int y1 = height / 2 - (b.y - q.center.y) * 111 / (1000 * q.zoom);
    if ((x < -3 && x1 < -3) || (y < -3 && y1 < -3) || (x > width + 3 && x1 > width + 3) ||
        (y > height + 3 && y1 > height + 3))
      return;
    const int dx = std::abs(x - x1), dy = -std::abs(y - y1);
    int err = dx + dy;
    unsigned steps = 0;
    for (;;) {
      if (!dash || steps++ % dash < 2) {
        for (int j = y - thickness; j <= y + thickness; ++j)
          for (int i = x - thickness; i <= x + thickness; ++i) {
            if (i < 0 || i >= width || j < 0 || j >= height) continue;
            auto& byte = r.pixels[(j * width + i) / 8];
            if (ink)
              byte |= 128u >> (i % 8);
            else
              byte &= ~(128u >> (i % 8));
          }
      }
      if (x == x1 && y == y1) break;
      int twice = err * 2;
      if (twice >= dy) {
        err += dy;
        x += x < x1 ? 1 : -1;
      }
      if (twice <= dx) {
        err += dx;
        y += y < y1 ? 1 : -1;
      }
    }
  }
  bool draw(const Request& q, Result& r) {
    unsigned closest = 100 * q.zoom, label = 0;
    if (!area(q.center, 1100 * q.zoom, [&](data::Cell a, data::Cell b) {
          for (unsigned i = a.line; i < b.line; ++i) {
            data::Stroke l;
            if (!get(strokes, i, l) || !contains(l.a) || !contains(l.b)) return false;
            const auto style = l.style & 255u;
            const auto d = distance(q.center, l.a);
            if ((l.style >> 8) && d < closest) {
              closest = d;
              label = l.style >> 8;
            }
            if (style == 1 || style == 3 || (style == 0 && q.zoom < 8) || q.zoom <= 2)
              line(r, q, l.a, l.b, style == 1 && q.zoom == 1 ? 1 : 0, true,
                   style == 2   ? 5
                   : style == 4 ? 3
                                : 0);
          }
          return true;
        }))
      return false;
    if (label) {
      Place near;
      if (label > h.names || !place(label - 1, near)) return false;
      std::strcpy(r.nearby, near.name);
    }
    if (q.job == Job::route) {
      for (int pass = 0; pass < 2; ++pass)
        for (unsigned i = 1; i < length; ++i)
          line(r, q, m.path[i - 1], m.path[i], pass ? 1 : 2, pass);
      if (r.gap < 1000) line(r, q, q.destination, q.destination, 3);
      for (unsigned i = length; i > 2; --i) {
        const Point a = m.path[i - 1], b = m.path[i - 2], c = m.path[i - 3];
        r.turnIn += distance(a, b);
        const double x = b.x - a.x, y = b.y - a.y, u = c.x - b.x, v = c.y - b.y;
        const double angle = std::atan2(x * v - y * u, x * u + y * v);
        if (std::fabs(angle) > 0.78) {
          r.turn = angle > 0 ? -1 : 1;
          break;
        }
      }
    }
    return true;
  }
  bool place(unsigned i, Place& p) {
    return get(names, i, p) && contains(p.point) && p.name[39] == 0 && p.kind[15] == 0;
  }
  Status lookup(const Request& q, Result& r) {
    unsigned lo = 0, hi = h.names;
    while (lo < hi) {
      const unsigned mid = (lo + hi) / 2;
      Place p;
      if (!place(mid, p)) return Status::damaged;
      unsigned j = 0;
      while (q.query[j] && lower(p.name[j]) == lower(q.query[j])) ++j;
      if (lower(p.name[j]) < lower(q.query[j]))
        lo = mid + 1;
      else
        hi = mid;
    }
    if (q.offset > h.names - lo) return Status::ready;
    for (unsigned i = lo + q.offset; i < h.names; ++i) {
      Place p;
      if (!place(i, p)) return Status::damaged;
      if (!prefix(p.name, q.query)) break;
      if (r.count == pageSize) {
        r.more = true;
        break;
      }
      r.hits[r.count++] = p;
    }
    return Status::ready;
  }

 public:
  Engine(data::Memory& memory, Source& input) : m(memory), source(input) {}
  Status run(const Request& q, Result& r) {
    clear(r);
    r.serial = q.serial;
    failed = false;
    length = 0;
    if (!header()) return Status::damaged;
    r.date = h.date;
    if (q.job == Job::lookup) return lookup(q, r);
    if (!contains(q.center) || (q.job == Job::route && !contains(q.destination)))
      return Status::outside;
    if (q.zoom < 1 || q.zoom > 8) return Status::damaged;
    if (q.job == Job::route) {
      auto status = search(q, r);
      if (status != Status::ready) return status;
    }
    return draw(q, r) ? Status::ready : Status::damaged;
  }
};
}  // namespace maps
