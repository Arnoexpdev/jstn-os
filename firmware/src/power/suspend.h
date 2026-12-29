#pragma once

namespace power {
enum class SleepResult { keyboard, cellular, otherWake, failed, keypadUnavailable };
enum class SleepActivity { idle, busy, wake };
struct SleepReport {
  SleepResult result = SleepResult::failed;
  int status = -1;
  int cause = 0;
  unsigned completed = 0;
  unsigned rejected = 0;
};

using StandbyService = SleepActivity (*)();

// The adapter owns pin setup and teardown, even if timer setup fails.
template<class Adapter>
SleepReport suspend(Adapter& board, StandbyService service) {
  SleepReport report;
  if (board.arm(service != nullptr)) {
    unsigned consecutiveRejections = 0;
    for (;;) {
      if (!board.keypadAvailable()) {
        report.result = SleepResult::keypadUnavailable;
        break;
      }
      if (board.keyPressed()) {
        report.result = SleepResult::keyboard;
        break;
      }
      const auto activity = service ? service() : SleepActivity::idle;
      if (activity == SleepActivity::wake) {
        report.result = SleepResult::cellular;
        break;
      }
      if (activity == SleepActivity::busy) {
        board.wait(10);
        continue;
      }
      report.status = board.sleep();
      report.cause = board.cause(report.status);
      if (board.completed(report.status)) {
        ++report.completed;
        consecutiveRejections = 0;
      } else if (board.rejected(report.status)) {
        ++report.rejected;
        // Do not leave a live CPU behind a sleeping display indefinitely.
        if (++consecutiveRejections >= 8) break;
      } else break;
      if (board.usbRecovery()) {
        report.result = SleepResult::otherWake;
        break;
      }
      if (board.rejected(report.status)) board.wait(20);
    }
  }
  board.disarm();
  return report;
}
}
