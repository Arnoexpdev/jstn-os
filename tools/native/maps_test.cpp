#include "maps/service.h"
#include "maps/nmea.h"
#include "maps/view.h"
#include "shell/shell.h"
#include "headless/fixture_storage.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace maps;
namespace {
// Exercise the same text placement as the 240 x 320 display, with a 6 x 8 font.
struct CreditCanvas {
  int x = 0, y = 0;
  bool credit = false, license = false;
  void setCursor(int a, int b) { x = a; y = b; }
  void setTextColor(int) {}
  void fillRect(int, int, int, int, int) {}
  void drawRect(int, int, int, int, int) {}
  void drawFastHLine(int, int, int, int) {}
  void fillCircle(int, int, int, int) {}
  void print(const char* line) {
    if (x < 0 || x + 6 * std::strlen(line) > 240 || y < 0 || y + 8 > 320) return;
    if (std::strstr(line, "OpenStreetMap")) credit = true;
    if (std::strstr(line, "ODbL")) license = true;
  }
};

void attributionChecks() {
  State s{};
  s.connected = true;
  s.result.status = Status::ready;
  const Screen screens[] = {Screen::menu, Screen::map, Screen::navigation};
  for (auto screen : screens) {
    s.screen = screen;
    CreditCanvas canvas;
    view::draw(canvas, s);
    assert(canvas.credit && canvas.license);
  }
}
}  // namespace

struct File : Source {
  FILE* f;
  bool read(uint32_t page, uint8_t* data) override {
    return !std::fseek(f, page * 4096, SEEK_SET) && std::fread(data, 1, 4096, f) == 4096;
  }
  bool cancelled() override { return false; }
};

void gpsChecks() {
  Nmea input;
  Fix gps;
  auto sentence = [&](const char* body, bool damage = false) {
    unsigned check = 0;
    for (auto p = body; *p; ++p) check ^= *p;
    char line[120];
    std::snprintf(line, sizeof(line), "$%s*%02X\r\n", body, check + damage);
    for (auto p = line; *p; ++p) input.feed(*p, 25, gps);
  };
  sentence("GNGGA,000000,1258.2000,N,07735.4600,E,1,08,1.0,", true);
  assert(!gps.valid);
  sentence("GNGGA,000000,1258.2000,N,07735.4600,E,1,08,1.0,");
  assert(gps.valid && gps.point.x == 77591000 && gps.point.y == 12970000 && gps.satellites == 8);
  sentence("GPGGA,000001,,,,,0,00,99,");
  assert(!gps.valid);
  sentence("GPGGA,000001,1261.0000,N,07735.4600,E,1,10,1.0,");
  assert(!gps.valid);
  sentence("GPGGA,000001,1258.2000,N,07735.4600,E,6,10,1.0,");
  assert(!gps.valid);
}
void movementChecks() {
  struct Delayed : Port {
    int requests = 0;
    unsigned last = 0;
    bool done = false, cancelled = false;
    void gps(bool, uint32_t, Fix&) override {}
    void submit(const Request& req) override {
      last = req.serial;
      ++requests;
    }
    bool poll(uint32_t serial, Result& out) override {
      if (!done || serial != last || cancelled) return false;
      out.status = Status::ready;
      done = false;
      return true;
    }
    bool idle() override { return false; }
    void cancel() override { cancelled = true; }
  } board;
  State s;
  s.screen = Screen::map;
  s.cursor = {77593000, 12971000};
  s.scale = 4;
  s.result.status = Status::busy;
  assert(key(s, 'n') && s.screen == Screen::map);
  s.result.status = Status::ready;
  std::strcpy(s.mapName, "Market");
  // Direct navigation still works when the private pin store is unavailable.
  assert(!s.available && tap(s, 200, 281));
  assert(s.screen == Screen::navigation && s.result.status == Status::waiting);
  assert(!std::strcmp(s.label, "Market") && s.action == Action::none);
  s.fix.point = {77590000, 12970000};
  s.fix.at = 0;
  s.fix.valid = true;
  port() = &board;
  service(s, true, false, 5000);
  assert(!board.requests && s.result.status == Status::waiting);
  s.fix.at = 5100;
  service(s, true, false, 5100);
  assert(board.requests == 1 && s.result.status == Status::busy);
  assert(s.request.job == Job::route && s.request.center.x == 77590000 &&
         s.request.center.y == 12970000 && s.request.destination.x == 77593000 &&
         s.request.destination.y == 12971000);
  board.done = true;
  service(s, true, true, 5101);
  assert(s.result.status == Status::busy);
  service(s, true, false, 5102);
  assert(s.result.status == Status::ready);
  s.fix.point.x += 200;
  service(s, true, false, 5200);
  assert(board.requests == 1);
  s.fix.at = 9500;
  service(s, true, false, 9500);
  assert(board.requests == 2 && s.refreshing);
  assert(s.request.center.x == 77590200 && s.request.destination.x == 77593000);
  service(s, true, false, 14600);
  assert(s.result.status == Status::waiting && board.cancelled && !s.refreshing);
  assert(back(s) && s.screen == Screen::map && s.request.job == Job::browse);
  assert(s.cursor.x == 77593000 && s.cursor.y == 12971000 && s.scale == 4);
  s.result.status = Status::ready;
  assert(key(s, 'd') && !*s.mapName);
  s.result.status = Status::ready;
  assert(key(s, 'n') && s.target.x == 77594152 && !std::strcmp(s.label, "Marked location"));
  assert(!s.book.count && s.action == Action::none);
  port() = nullptr;
}
void controllerChecks() {
  shell::State ui;
  auto& s = ui.map;
  uint32_t now = 100;
  auto tick = [&] { service(s, true, false, now); };
  auto keypress = [&](char k) {
    assert(shell::key(ui, k));
    tick();
  };
  assert(shell::tap(ui, 20, 300));
  tick();
  assert(s.available && !s.book.count);
  keypress('s');
  keypress('\n');
  assert(s.screen == Screen::menu && s.message);
  s.fix.at = now;
  s.fix.valid = true;
  s.fix.point = {77593000, 12971000};
  keypress('\n');
  assert(s.screen == Screen::editor);
  keypress('a');
  fixture::failWrites(true);
  keypress('\n');
  assert(s.message && *s.label == 'a' && !s.book.count);
  fixture::failWrites(false);
  keypress('\n');
  assert(s.book.count == 1 && s.book.pins[0].id == 1);
  keypress('d');
  keypress('\b');
  assert(s.book.count == 1 && s.screen == Screen::saved);
  keypress('d');
  fixture::failWrites(true);
  keypress('\n');
  assert(s.book.count == 1 && s.screen == Screen::remove && s.message);
  fixture::failWrites(false);
  keypress('\b');
  now += 5100;
  keypress('\n');
  assert(s.result.status == Status::unavailable);
  s.fix.at = now;
  service(s, true, true, now);
  assert(s.screen == Screen::navigation && s.target.x == 77593000);
  tick();
  assert(s.result.status == Status::unavailable);
  keypress('\b');
  keypress('d');
  keypress('\n');
  assert(s.book.count == 0 && s.book.next == 2);
  fixture::failReads(true);
  pins(s, Action::load);
  assert(!s.available);
  fixture::failReads(false);
  assert(storage::write(keyName, "bad", 3));
  pins(s, Action::load);
  assert(!s.available);
}
int main(int argc, char** argv) {
  assert(argc == 2);
  attributionChecks();
  File source;
  source.f = std::fopen(argv[1], "rb");
  assert(source.f);
  static data::Memory memory;
  Engine engine(memory, source);
  Request q;
  Result r;
  q.job = Job::lookup;
  std::strcpy(q.query, "mArkET");
  q.offset = 64;
  assert(engine.run(q, r) == Status::ready && r.count == 4 && r.more);
  assert(!std::strcmp(r.hits[0].name, "Market 64"));
  q.job = Job::route;
  q.center = {77591000, 12971000};
  q.destination = {77593000, 12971000};
  assert(engine.run(q, r) == Status::ready && r.metres == 438 && r.turn == -1 && r.turnIn == 108);
  assert(!r.gap);
  q.destination.x += 90;
  assert(engine.run(q, r) == Status::ready && r.gap == 9);
  q.destination = {77594100, 12971200};
  assert(engine.run(q, r) == Status::ready && r.gate && r.metres == 438 && r.gap > 100);
  q.destination = {77594000, 12971000};
  assert(engine.run(q, r) == Status::noPath);
  q.center.x = 77593000;
  q.destination.x = 77591000;
  assert(engine.run(q, r) == Status::noPath);
  q.destination.x = 77599000;
  assert(engine.run(q, r) == Status::noRoad);
  q.destination.x = 78000000;
  assert(engine.run(q, r) == Status::outside);
  std::fclose(source.f);
  gpsChecks();
  movementChecks();
  controllerChecks();
}
