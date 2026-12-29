#include "../src/power/battery.h"
#include "../src/os/hal/keyboard.h"
#include "../src/radio/radio.h"
#include "../src/shell/shell.h"

#include <cassert>

namespace {
radio::State actual = radio::State::off;

radio::State observe() {
  return actual;
}

bool success(bool enabled) {
  actual = enabled ? radio::State::on : radio::State::off;
  return true;
}

bool failure(bool) {
  return false;
}

bool noTransition(bool) {
  return true;
}
}

int main() {
  keyboard::HeldKeys keys;
  assert(keys.update(1, true));
  assert(!keys.update(1, true));
  assert(keys.update(40, true));
  assert(!keys.update(1, false));
  assert(keys.update(1, true));
  assert(!keys.update(40, true));

  keyboard::WakeSequence wake;
  assert(!wake.press(' ', 0));
  assert(!wake.press('\n', 100));
  assert(wake.press(' ', 110));
  assert(!wake.press(' ', 111));
  assert(!wake.press('\n', 200));
  assert(!wake.press(' ', 200 + keyboard::WakeSequence::timeoutMs));
  assert(!wake.press('\n', 5000));
  assert(!wake.press('x', 5001));
  assert(!wake.press(' ', 5002));
  assert(!wake.press('\n', UINT32_MAX - 10));
  assert(wake.press(' ', 10));

  const auto low = power::batterySnapshot(15, 3600, 0x02, 0);
  assert(power::isLow(low) && low.supply == power::Supply::battery);
  assert(!power::isLow(power::batterySnapshot(16, 3650, 0x02, 0)));
  const auto charging = power::batterySnapshot(72, 3800, 0x36, 0x80);
  assert(charging.supply == power::Supply::external && charging.charge == power::Charge::charging);
  assert(power::batterySnapshot(100, 4200, 0x3e, 0x80).charge == power::Charge::full);
  const auto missing = power::batterySnapshot(101, -1, -1, -1);
  assert(missing.percent == -1 && missing.supply == power::Supply::unknown);
  assert(missing.charge == power::Charge::unknown && !power::isLow(missing));
  assert(power::batterySnapshot(60, 3700, 0x02, -1).supply == power::Supply::unknown);
  assert(power::batterySnapshot(60, 3700, 0xe2, 0).supply == power::Supply::unknown);

  assert(radio::set(true, success, observe).applied);
  const auto failedOff = radio::set(false, failure, observe);
  assert(!failedOff.applied && failedOff.state == radio::State::on);
  assert(radio::set(false, success, observe).applied);
  const auto failedOn = radio::set(true, failure, observe);
  assert(!failedOn.applied && failedOn.state == radio::State::off);
  assert(!radio::set(true, noTransition, observe).applied);

  shell::State state;
  assert(!shell::tap(state, 169, 40));
  assert(shell::tap(state, 30, 15) && state.shade.open);
  assert(shell::tap(state, shell::shadePowerX + 3, shell::shadePowerY + 3));
  assert(state.page == shell::Page::power);
  assert(shell::tap(state, 20, shell::powerSecondY + 3));
  assert(state.page == shell::Page::shutdownConfirm && state.powerAction == shell::PowerAction::none);
  assert(shell::tap(state, 20, shell::powerSecondY + 3));
  assert(state.page == shell::Page::power && state.powerAction == shell::PowerAction::none);
  assert(shell::tap(state, 20, shell::powerSecondY + 3));
  assert(shell::tap(state, 20, shell::powerFirstY + 3));
  assert(state.powerAction == shell::PowerAction::shutdown);

  shell::start(state, nullptr);
  assert(shell::key(state, 'p') && state.page == shell::Page::power);
  assert(shell::tap(state, 20, shell::powerFirstY + 3));
  assert(state.powerAction == shell::PowerAction::sleep);
}
