#include "os/power_coordinator.h"
#include <cassert>
#include <initializer_list>

namespace {
using Action = shell::PowerAction;
shell::State state;
uint32_t id, submitted, now;
Action action;
unsigned restores, sleeps, shutdowns, canceled, reconciled;
uint32_t randomValue;
unsigned draws;
shell::PowerFace submittedFace;
power::SleepResult wake = power::SleepResult::keyboard;
bool resleepRequested, historyOk, interrupted, radioOk = true, displayOk = true;
unsigned callChecks, scans, polls, saved;
bool busy, active, messagesOn = true;
struct Modem {
  static void checkCalls() { ++callChecks; }
  static bool inboxAvailable() { return true; }
  static void checkInbox(uint32_t) { ++scans; }
  static bool busy() { return ::busy; }
  static void poll(uint32_t) { ++polls; }
  static bool callActive() { return active; }
  static unsigned received() { return saved; }
};

struct Fake {
  static void refreshBattery() {}
  static bool turnOff() { return radioOk; }
  static void observeRadios() {}
  static void restoreRadios() { ++restores; }
  static void log(const char*) {}
  static uint64_t clockNowMs() { return 0; }
  static uint32_t metricsTime() { return now; }
  static uint32_t faceRandom() { ++draws; return randomValue; }
  static uint32_t submit(Action requested) {
    submittedFace = state.powerFace;
    action = requested;
    return id = displayOk ? 7 : 0;
  }
  static void clearTerminal() { action = Action::none; }
  static void cancel(uint32_t frame) { assert(frame == 7); ++canceled; }
  static void aborted(uint32_t) {}
  static void displayFailed() {}
  static void supplyChanged() {}
  static uint64_t prepare() { return 0; }
  static bool modemStopped() { return false; }
  static bool messagesEnabled() { return messagesOn; }
  static bool inputDuringFrame() { return ::interrupted; }
  static void interrupted(bool, bool) {}
  static void startPolling() {}
  static power::SleepActivity service() { return power::SleepActivity::idle; }
  static void reconcile() { ++reconciled; }
  static void markCellularWake() {}
  static void resleep(bool value) { resleepRequested = value; }
  static bool refreshHistory() { return historyOk; }
  static void keyboardWake() {}
  static power::SleepResult sleep(bool stopped, power::StandbyService callback, uint64_t) {
    assert(!stopped && callback == service && !id);
    ++sleeps;
    return wake;
  }
  static power::ShutdownResult shutdown() {
    ++shutdowns;
    return power::ShutdownResult::unavailable;
  }
};

void begin(Action a = Action::sleep) {
  state.powerAction = a;
  runtime::executePowerAction<Fake>(state);
}
bool complete(uint32_t number, shell::FrameResult result = shell::FrameResult::complete) {
  shell::FrameCompletion frame{};
  frame.request.id = number;
  frame.request.terminal = action;
  frame.result = result;
  frame.finishedUs = now;
  return runtime::completeTerminal<Fake>(state, {id, submitted, action}, number != 0, frame);
}
}

int main() {
  cellular::StandbyPollSchedule schedule;
  schedule.start(100);
  using Activity = power::SleepActivity;
  assert(runtime::serviceStandby<Modem>(schedule, 100, 0) == Activity::idle);
  assert(callChecks == 1 && polls == 1 && scans == 0);
  busy = true;
  assert(runtime::serviceStandby<Modem>(schedule, 30100, 0) == Activity::busy);
  assert(callChecks == 2 && scans == 0);
  busy = false;
  saved = 1;
  assert(runtime::serviceStandby<Modem>(schedule, 30110, 0) == Activity::wake);
  assert(scans == 1 && polls == 3);
  active = true;
  assert(runtime::serviceStandby<Modem>(schedule, 30120, 1) == Activity::wake);
  state.keyboardAvailable = true;
  state.battery.supply = power::Supply::external;
  begin();
  begin(Action::shutdown);
  assert(!id && !draws);
  state.battery.supply = power::Supply::battery;
  radioOk = false;
  begin();
  assert(!id && !draws && restores == 1);
  radioOk = true;
  displayOk = false;
  begin();
  assert(!id && action == Action::none && restores == 2 && draws == 1);
  displayOk = true;
  begin();
  assert(!complete(6) && id == 7);
  assert(complete(7, shell::FrameResult::busyTimeout) && !id && restores == 3);
  begin();
  now = shell::terminalFrameDeadlineUs;
  assert(complete(0) && !id && canceled == 2 && restores == 4);
  now = 0;
  begin();
  state.battery.supply = power::Supply::external;
  assert(complete(7) && restores == 5);
  state.battery.supply = power::Supply::battery;
  begin();
  interrupted = true;
  assert(complete(7) && restores == 6);
  interrupted = false;
  assert(!sleeps && !shutdowns);
  begin();
  assert(complete(7) && sleeps == 1 && reconciled == 1 && restores == 7);
  assert(!complete(7) && sleeps == 1);
  begin(Action::shutdown);
  assert(complete(7, shell::FrameResult::deadline) && !shutdowns);
  begin(Action::shutdown);
  assert(complete(7) && shutdowns == 1);
  begin();
  wake = power::SleepResult::cellular;
  resleepRequested = true;
  assert(complete(7) && !resleepRequested);
  historyOk = true;
  begin();
  assert(complete(7) && resleepRequested);
  begin();
  state.phone.setActive();
  assert(complete(7) && sleeps == 3 && restores == 10 && state.page == shell::Page::home);

  // Both actions take one fresh draw before submission, including consecutive
  // identical choices. A delayed completion must not roll the face again.
  state.phone.setEnded(false);
  using Face = shell::PowerFace;
  const Face expected[] = {Face::pip, Face::alpine, Face::orbit, Face::orbit, Face::pip};
  const uint32_t samples[] = {0, 1, 2, 5, UINT32_MAX};
  for (auto request : {Action::sleep, Action::shutdown}) {
    for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); ++i) {
      const unsigned before = draws;
      randomValue = samples[i];
      begin(request);
      assert(id && action == request && submittedFace == expected[i]);
      assert(!complete(6) && state.powerFace == expected[i]);
      assert(complete(7, shell::FrameResult::busyTimeout));
      assert(draws == before + 1);
    }
  }
  wake = power::SleepResult::keypadUnavailable;
  begin();
  assert(complete(7) && !state.keyboardAvailable && state.page == shell::Page::power);
  assert(state.powerMessage);
  state.keyboardAvailable = true;
  messagesOn = false;
  interrupted = true;
  const unsigned before = sleeps;
  begin();
  assert(complete(7) && state.page == shell::Page::power && sleeps == before);
}
