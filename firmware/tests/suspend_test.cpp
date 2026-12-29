#include "power/suspend.h"
#include <cassert>

namespace {
struct Fake {
  bool timer = true, usb = false, armed = false, service = false;
  bool keypadAvailable() { return polls < loseKeypadAfter; }
  int loseKeypadAfter = 20;
  int keyAt = 9, attempts = 0, polls = 0, waits = 0, status = 0, cleanup = 0;
  bool arm(bool enabled) { armed = true; service = enabled; return timer; }
  bool keyPressed() { assert(armed && polls < 10); return ++polls == keyAt; }
  void wait(int ms) { waits += ms; }
  int sleep() { ++attempts; return status; }
  bool completed(int code) { return code == 0; }
  bool rejected(int code) { return code == 1; }
  int cause(int code) { return code ? 0 : 7; }
  bool usbRecovery() { return usb; }
  void disarm() { assert(armed); armed = false; ++cleanup; }
};
int calls;
power::SleepActivity service() {
  return ++calls == 1 ? power::SleepActivity::busy : power::SleepActivity::wake;
}
}

int main() {
  using namespace power;
  Fake board;
  board.timer = false;
  assert(suspend(board, nullptr).result == SleepResult::failed);
  assert(board.cleanup == 1 && board.polls == 0);
  board = {};
  board.keyAt = 1;
  assert(suspend(board, service).result == SleepResult::keyboard);
  assert(board.cleanup == 1 && calls == 0 && board.attempts == 0);
  board = {};
  assert(suspend(board, service).result == SleepResult::cellular);
  assert(board.service && board.waits == 10 && board.attempts == 0 && board.cleanup == 1);
  board = {};
  board.status = 1;
  board.keyAt = 3;
  auto report = suspend(board, nullptr);
  assert(report.rejected == 2 && report.completed == 0 && board.waits == 40);
  assert(!board.service && report.result == SleepResult::keyboard && board.cleanup == 1);
  board = {};
  board.status = 1;
  report = suspend(board, nullptr);
  assert(report.rejected == 8 && report.result == SleepResult::failed && board.cleanup == 1);
  board = {};
  board.loseKeypadAfter = 2;
  report = suspend(board, nullptr);
  assert(report.completed == 2 && report.result == SleepResult::keypadUnavailable && board.cleanup == 1);
  board = {};
  board.usb = true;
  report = suspend(board, nullptr);
  assert(report.result == SleepResult::otherWake && report.cause == 7 && report.completed == 1);
  board = {};
  board.status = -2;
  report = suspend(board, nullptr);
  assert(report.result == SleepResult::failed && report.status == -2 && board.cleanup == 1);
}
