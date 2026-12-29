#pragma once
#include "engine.h"
#include "../os/hal/blob_store.h"

namespace maps {
// The host preview and the board bind these hooks once before the first tick.
// poll must discard stale completions without overwriting the visible result.
struct Port {
  virtual void gps(bool active, uint32_t now, Fix& fix) = 0;
  virtual void submit(const Request&) = 0;
  virtual bool poll(uint32_t serial, Result&) = 0;
  virtual bool idle() = 0;
  virtual void cancel() {}
  virtual ~Port() = default;
};
inline Port*& port() {
  static Port* value = nullptr;
  return value;
}

struct Stored {
  Book book;
  uint32_t crc;
};
constexpr char keyName[] = "map_pins_v1";
static_assert(sizeof(Pin) == 40 && sizeof(Stored) == 812, "pin format");
inline bool valid(const Stored& data) {
  const auto& book = data.book;
  if (book.count > capacity || !book.next ||
      data.crc != checksum(reinterpret_cast<const uint8_t*>(&book), sizeof(book)))
    return false;
  for (unsigned i = 0; i < book.count; ++i) {
    const auto& pin = book.pins[i];
    if (!valid(pin.point) || !pin.id || pin.id >= book.next || !pin.name[0] || pin.name[27])
      return false;
    if (i && pin.id <= book.pins[i - 1].id) return false;
    for (const char* p = pin.name; *p; ++p)
      if (*p < 32 || *p > 126) return false;
  }
  return true;
}
inline void pins(State& s, Action action) {
  Stored tmp{};
  if (action == Action::load) {
    size_t bytes = sizeof(tmp);
    const auto rc = storage::read(keyName, &tmp, bytes);
    s.available = rc == storage::ReadResult::missing ||
                  (rc == storage::ReadResult::ok && bytes == sizeof(tmp) && valid(tmp));
    if (s.available && rc == storage::ReadResult::ok) s.book = tmp.book;
    if (!s.available) s.message = "Pin storage unavailable";
    return;
  }
  tmp.book = s.book;
  auto& book = tmp.book;
  if (!s.available || s.hit >= capacity || s.hit > book.count) return;
  if (action == Action::remove) {
    if (s.hit >= book.count) return;
    for (unsigned i = s.hit + 1; i < book.count; ++i) book.pins[i - 1] = book.pins[i];
    book.pins[--book.count] = {};
  } else {
    auto& pin = book.pins[s.hit];
    if (!s.editing) {
      if (s.hit != book.count || book.next == UINT32_MAX) return;
      ++book.count;
      pin.id = book.next++;
      pin.point = s.target;
    }
    std::memset(pin.name, 0, sizeof(pin.name));
    std::strcpy(pin.name, s.label);
  }
  tmp.crc = checksum(reinterpret_cast<const uint8_t*>(&book), sizeof(book));
  if (!valid(tmp) || !storage::write(keyName, &tmp, sizeof(tmp))) {
    s.message = "Write failed - retry";
    return;
  }
  s.book = book;
  go(s, Screen::saved);
  if (action == Action::save) s.row = s.hit;
  s.message = action == Action::save ? "Place saved" : "Place deleted";
}

inline bool service(State& s, bool active, bool interrupted, uint32_t now) {
  auto* device = port();
  if (!active) {
    if (device) device->gps(false, now, s.fix);
    if (s.result.status == Status::busy) s.submit = true;
    if (s.screen == Screen::navigation) {
      request(s, Job::none);
      s.result.status = Status::waiting;
    }
    s.fresh = false;
    s.fix.valid = false;
    return false;
  }
  s.connected = device != nullptr;
  if (device) device->gps(true, now, s.fix);
  const bool fresh = s.fix.valid && valid(s.fix.point) && now - s.fix.at < 5000;
  const bool transition = fresh != s.fresh;
  s.fresh = fresh;
  bool changed = transition || s.action != Action::none;
  const Action action = s.action;
  s.action = Action::none;
  if (action == Action::locate) {
    if (fresh)
      edit(s, s.fix.point);
    else
      s.message = "Wait for a fresh GPS fix";
  } else if (action != Action::none)
    pins(s, action);
  if (interrupted) return changed;
  if (device && s.screen != Screen::navigation && s.request.job == Job::none && !device->idle())
    device->cancel();
  if (s.screen == Screen::navigation) {
    if (!device && s.result.status != Status::unavailable) {
      s.result.status = Status::unavailable;
      changed = true;
    } else if (device && !fresh && s.result.status != Status::waiting) {
      if (device) device->cancel();
      request(s, Job::none);
      s.result.status = Status::waiting;
      changed = true;
    } else if (fresh && (s.result.status == Status::waiting ||
                         (s.result.status == Status::ready && now - s.lastRoute >= 4000 &&
                          distance(s.cursor, s.fix.point) >= 18))) {
      const bool refresh = s.result.status == Status::ready;
      s.cursor = s.fix.point;
      s.lastRoute = now;
      request(s, Job::route);
      s.refreshing = refresh;
      changed = true;
    }
  }
  if (s.submit) {
    s.submit = false;
    if (device)
      device->submit(s.request);
    else
      s.result.status = Status::unavailable;
    changed = true;
  }
  if (device && s.result.status == Status::busy && device->poll(s.request.serial, s.result)) {
    s.refreshing = false;
    changed = true;
  }
  if (transition || (s.screen == Screen::menu && now - s.tick >= 5000)) {
    s.tick = now;
    if (s.screen == Screen::menu && fresh) changed = true;
  }
  return changed;
}
}  // namespace maps
