#include "../src/cellular/cellular.h"

#include <cassert>
#include <cstring>

namespace {
bool powered = false;
bool keyDown = false;
const char* sent = nullptr;

void power(bool enabled) { powered = enabled; }
void key(bool pressed) { keyDown = pressed; }
void send(const char* command) { sent = command; }

void expect(const char* command) {
  assert(sent != nullptr && std::strcmp(sent, command) == 0);
}

void startup(cellular::Session& session, uint32_t now) {
  session.enable(now);
  assert(powered && !keyDown);
  session.tick(now + 10);
  assert(keyDown);
  session.tick(now + 60);
  assert(!keyDown);
  session.tick(now + 1060);
  expect("AT");
}

void identify(cellular::Session& session, const char* next = "AT+CPIN?") {
  session.line("OK", 1060);
  expect("ATE0");
  session.line("OK", 1060);
  expect("AT+CMEE=1");
  session.line("OK", 1060);
  expect("AT+CGMM");
  session.line("A7682E", 1060);
  session.line("OK", 1060);
  assert(session.snapshot().modem == cellular::Modem::ready);
  expect(next);
}

void readySim(cellular::Session& session, uint32_t when) {
  session.line("+CPIN: READY", when);
  session.line("OK", when);
  expect("AT+CEREG?");
}
}

int main() {
  using namespace cellular;
  Session session({power, key, send});
  startup(session, 0);
  for (uint32_t now = 1760; now <= 19000; now += 700) {
    session.tick(now);
  }
  assert(session.snapshot().modem == Modem::unavailable);
  assert(session.stopped() && !powered);

  startup(session, 0);
  identify(session);
  session.line("+CME ERROR: 10", 1100);
  assert(session.snapshot().sim == Sim::absent);
  session.tick(6100);
  session.line("+CME ERROR: 13", 6100);
  assert(session.snapshot().sim == Sim::unreadable);
  session.tick(11100);
  session.line("+CME ERROR: 11", 11100);
  assert(session.snapshot().sim == Sim::locked);

  session.tick(16100);
  readySim(session, 16100);
  session.line("+CEREG: 0,1", 16100);
  session.line("OK", 16100);
  expect("AT+CSQ");
  session.line("+CSQ: 19,99", 16100);
  session.line("OK", 16100);
  assert(session.snapshot().sim == Sim::ready);
  assert(session.snapshot().network == Network::home && bars(session.snapshot()) == 4);

  session.tick(21100);
  readySim(session, 21100);
  session.line("+CEREG: 0,2", 21100);
  session.line("OK", 21100);
  assert(session.snapshot().network == Network::searching);
  assert(session.snapshot().rssi == -1 && bars(session.snapshot()) == -1);

  session.tick(26100);
  readySim(session, 26100);
  session.line("+CEREG: 0,5", 26100);
  session.line("OK", 26100);
  session.line("+CSQ: 99,99", 26100);
  session.line("OK", 26100);
  assert(session.snapshot().network == Network::roaming && bars(session.snapshot()) == -1);
  session.tick(31100);
  readySim(session, 31100);
  session.tick(32600);
  assert(session.snapshot().network == Network::unknown);

  session.disable(33000);
  expect("AT+CPOF");
  assert(session.snapshot().modem == Modem::off && powered);
  session.line("OK", 33001);
  assert(powered);
  session.line("NORMAL POWER DOWN", 33100);
  assert(session.stopped() && !powered);
  startup(session, UINT32_MAX - 30);
  session.disable(1200);
  assert(session.stopped() && !powered);

  Session withTime({power, key, send}, true);
  startup(withTime, 0);
  identify(withTime, "AT+CTZR=1");
  assert(!withTime.responseExpired(10059));
  assert(withTime.responseExpired(10060));
  withTime.line("ERROR", 1061);
  expect("AT+CPIN?");
  readySim(withTime, 1062);
}
