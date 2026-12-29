#include "apps/gadget_app.h"
#include <cassert>
#include <vector>

namespace {
using namespace gadget;
struct Sink {
  std::vector<KeyboardReport> keys;
  std::vector<MouseReport> mouse;
  bool fail = false;
  bool send(KeyboardReport report) { keys.push_back(report); return !fail; }
  bool send(MouseReport report) { mouse.push_back(report); return !fail; }
  void neutral() {
    const KeyboardReport k{};
    const MouseReport m{};
    assert(!memcmp(&keys.back(), &k, sizeof(k)));
    assert(!memcmp(&mouse.back(), &m, sizeof(m)));
  }
};

void keyboard() {
  Sink io;
  Controller<Sink> app(io);
  app.start();
  app.key(1, 'a', true, 1);
  app.poll(true, 1, 2);
  app.key(1, 'a', true, 3);
  assert(io.keys.empty() && !app.view().active);
  app.start();
  app.key(1, 'a', false, 4);
  app.key(1, 'a', true, 5);
  app.key(1, 'a', true, 6);
  assert(io.keys.size() == 1 && io.keys.back().keys[0] == 4);
  app.key(2, '!', true, 7);
  assert(io.keys.back().keys[1] == 30 && io.keys.back().modifiers == shift);
  app.key(2, 'z', false, 8);
  assert(!io.keys.back().keys[1] && !io.keys.back().modifiers);
  app.key(1, 0, false, 9);
  assert(!io.keys.back().keys[0]);
  app.touch(20, 80, true, true, 10);
  app.touch(80, 80, true, true, 11);
  app.key(30, 0, true, 12);
  assert(app.view().modifiers == 3);
  app.key(12, 'c', true, 13);
  assert(!app.view().modifiers && io.keys.back().modifiers == 3 && io.keys.back().keys[0] == 6);
  app.key(12, 0, false, 14);
  for (uint8_t code = 1; code <= 7; ++code) app.key(code, 'a' + code, true, 20);
  assert(io.keys.back().keys[5] == 10);
  app.poll(true, 1, 10020);
  assert(!app.view().active);
  io.neutral();
  for (int i = 32; i < 127; ++i) {
    uint8_t mods = 0;
    assert(usage(char(i), mods) && (mods == 0 || mods == shift));
  }
  uint8_t mods = 0;
  assert(usage('\n', mods) == 40 && usage('\b', mods) == 42 && usage(' ', mods) == 44);
  assert(!usage(0, mods) && !usage(char(255), mods));
}

void trackpad() {
  Sink io;
  Controller<Sink> app(io);
  app.poll(true, 1, 0);
  app.start();
  app.touch(120, 180, true, true, 1);
  app.touch(122, 181, true, false, 2);
  app.touch(0, 0, false, false, 120);
  assert(io.mouse.size() == 2 && io.mouse.front().buttons == 1 && !io.mouse.back().buttons);
  app.touch(100, 120, true, true, 200);
  app.touch(0, 0, false, false, 451);
  assert(io.mouse.size() == 2);
  app.touch(60, 240, true, true, 500);
  app.touch(70, 234, true, false, 510);
  assert(io.mouse.back().x == 20 && io.mouse.back().y == -12);
  app.touch(230, 0, true, false, 520);
  assert(io.mouse.back().x == 127 && io.mouse.back().y == -127);
  app.touch(0, 0, false, false, 530);
  assert(io.mouse.size() == 4);
  app.touch(210, 140, true, true, 600);
  app.touch(180, 151, true, false, 610);
  assert(io.mouse.size() == 4);
  app.touch(140, 165, true, false, 620);
  assert(io.mouse.back().wheel == -2 && !io.mouse.back().x);
  app.touch(180, 140, true, false, 630);
  assert(io.mouse.back().wheel == 2);
  app.touch(0, 0, false, false, 650);
  app.touch(160, 290, true, true, 700);
  assert(io.mouse.back().buttons == 2);
  app.touch(0, 0, false, false, 705);
  assert(!io.mouse.back().buttons);
  app.touch(40, 285, true, true, 710);
  app.touch(50, 250, true, false, 720);
  assert(io.mouse.back().buttons == 1 && io.mouse.back().y == -70);
  app.poll(true, 1, 5720);
  io.neutral();
  assert(!app.view().active);
}

void recovery() {
  Sink io;
  Controller<Sink> app(io);
  app.poll(true, 1, 0);
  app.start();
  app.key(1, 'd', true, 1);
  app.touch(50, 290, true, true, 2);
  app.poll(false, 2, 3);
  assert(!app.view().active && io.keys.size() == 1 && io.mouse.size() == 1);
  app.poll(true, 3, 4);
  io.neutral();
  app.key(1, 'f', true, 5);
  assert(!app.view().active && io.keys.size() == 2);
  app.start();
  app.poll(true, 5, 6);
  assert(!app.view().active);
  io.neutral();
  app.start();
  io.fail = true;
  app.key(1, 'w', true, 7);
  app.start();
  assert(!app.view().active);
  io.fail = false;
  app.poll(true, 5, 8);
  io.neutral();
  app.start();
  assert(app.view().active);
  app.stop();
  io.neutral();
}

void routing() {
  Sink io;
  App<Sink> app(io);
  app.device().poll(true, 1, 0);
  auto start = [&] { app.touch(120, 240, true, true, 1, true); };
  start();
  assert(!app.view().active);
  app.foreground(true);
  app.touch(120, 240, true, true, 1, false);
  app.touch(120, 240, true, false, 1, true);
  assert(!app.view().active);
  assert(app.key(11, '\b', true, 2, true) == Route::back);
  start();
  assert(app.view().active && io.keys.empty() && io.mouse.empty());
  app.touch(120, 240, false, false, 3, true);
  app.key(11, '\b', true, 4, false);
  assert(io.keys.empty() && io.mouse.empty());
  assert(app.key(11, '\b', true, 5, true) == Route::handled);
  assert(io.keys.back().keys[0] == 42);
  app.touch(120, 180, true, true, 6, true);
  assert(app.touch(20, 44, true, false, 7, true) == Route::handled);
  assert(app.touch(30, 2, true, false, 8, true) == Route::handled);
  app.touch(0, 0, false, false, 9, true);
  assert(app.view().active);
  assert(app.touch(20, 44, true, true, 10, true) == Route::back);
  assert(!app.view().active);
  io.neutral();
  start();
  app.touch(100, 300, true, true, 11, true);
  app.foreground(false);
  io.neutral();
  app.foreground(true);
  assert(!app.view().active);
  start();
  assert(app.touch(200, 42, true, true, 12, true) == Route::handled);
  assert(!app.view().active);
  start();
  assert(app.touch(30, 10, true, true, 13, true) == Route::shade);
  assert(!app.view().active);
  start();
  app.foreground(true, true);
  assert(!app.view().active);
  io.neutral();
}
}
int main() {
  routing();
  keyboard();
  trackpad();
  recovery();
}
