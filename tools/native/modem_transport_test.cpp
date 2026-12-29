#include <Arduino.h>
#include "platform/cellular_board.h"
#include "os/power_coordinator.h"
#include "headless/fixture_storage.h"
#include <cassert>
#include <iostream>

std::string pins;
uint32_t currentMs;
TestUart Serial1;
Log Serial;

void step(uint32_t now, const std::string& bytes = {}) {
  currentMs = now;
  Serial1.rx += bytes;
  cellular_board::poll(now);
}

void expect(const std::string& bytes) {
  if (Serial1.tx != bytes) std::cerr << "Unexpected TX: " << Serial1.tx << std::endl;
  assert(Serial1.tx == bytes);
  Serial1.tx.clear();
}

void boot() {
  cellular_board::setup();
  cellular_board::request(true);
  step(0);
  step(10);
  step(60);
  step(1060);
  const std::string expected =
#ifdef ATLAS_STANDBY_TRIAL
    "mode7in "
#endif
    "mode40out mode41out 40- 41- 40- mode8out 8- rx8192 115200/8/11/10 41+ 40+ 40- ";
  assert(pins == expected);
  pins.clear();
  expect("AT\r");
}

void recover(uint32_t now) {
  assert(cellular_board::stopped());
  assert(pins == "40- end 41- mode8in ");
  pins.clear();
  step(now + 1999);
  assert(pins.empty() && cellular_board::stopped());
  step(now + 2000);
  assert(!cellular_board::stopped());
  step(now + 2010);
  step(now + 2060);
  step(now + 3060);
  expect("AT\r");
  step(now + 3061, "OK\r");
  expect("ATE0\r");
}

namespace {
struct Standby {
  static messages::SmsService* inbox;
  static void checkCalls() { cellular_board::checkCallsAfterWake(); }
  static bool inboxAvailable() { return inbox->ready(); }
  static void checkInbox(uint32_t now) { inbox->checkInbox(1, now); }
  static bool busy() { return cellular_board::standbyBusy(); }
  static void poll(uint32_t now) { currentMs = now; cellular_board::poll(now); }
  static bool callActive() { return false; }
  static unsigned received() { return inbox->received(); }
};
messages::SmsService* Standby::inbox = nullptr;

// Replay a day of empty inboxes with alternating coverage. Let the real
// controller choose when to retry, check calls and scan both stores.
void runDay(messages::SmsService& sms) {
  Standby::inbox = &sms;
  cellular::StandbyPollSchedule schedule;
  const uint32_t start = currentMs;
  schedule.start(start);
  unsigned idle = 0, busy = 0, registrations = 0, queries = 0;
  for (uint32_t elapsed = 0; elapsed < 86400000;) {
    const bool covered = (elapsed / 60000) % 2;
    const auto result = runtime::serviceStandby<Standby>(schedule, start + elapsed, 0);
    assert(result != power::SleepActivity::wake);
    const std::string cmd = Serial1.tx;
    Serial1.tx.clear();
    if (cmd == "AT+CPIN?\r") Serial1.rx = "+CPIN: READY\rOK\r";
    else if (cmd == "AT+CEREG?\r") {
      ++registrations;
      Serial1.rx = covered ? "+CEREG: 0,1\rOK\r" : "+CEREG: 0,2\rOK\r";
    } else if (cmd == "AT+CSQ\r") Serial1.rx = "+CSQ: 17,99\rOK\r";
    else if (cmd == "AT+CLCC\r") { ++queries; Serial1.rx = "OK\r"; }
    else if (cmd == "AT+CMGL=4\r" || cmd == "AT+CPMS=\"SM\"\r" ||
             cmd == "AT+CPMS=\"ME\"\r") Serial1.rx = "OK\r";
    else assert(cmd.empty());
    if (result == power::SleepActivity::busy) {
      assert(++busy < 20);
      elapsed += 10;
    } else {
      assert(cmd.empty() && cellular_board::standbyReady());
      busy = 0;
      ++idle;
      elapsed += 500;
    }
  }
  assert(idle > 160000 && registrations > 15000 && queries > 19000);
  assert(sms.inboxChecks() > 1000 && !sms.received());
  std::cout << "timer sleeps=" << idle << " registration checks=" << registrations
            << " call checks=" << queries << " inbox scans=" << sms.inboxChecks() << '\n';
}
}

int main(int argc, char** argv) {
  fixture::failReads(false);
  boot();
  const std::string scenario = argc > 1 ? argv[1] : "normal";
  if (scenario == "overflow") {
    step(1061, std::string(368, 'x') + "OK\r");
    assert(Serial1.reads == 256 && Serial.count == 0);
    step(1062);
    assert(Serial1.reads == 368 && Serial.count == 1);
    recover(1062);
    return 0;
  }
  if (scenario == "disconnect") {
    Serial1.limit = 2;
    step(1061, "OK\r");
    expect("AT\r");  // only two bytes of ATE0 and the separate terminator
    Serial1.limit = 0;
    step(2560);
    assert(!cellular_board::stopped());
    step(2561);
    expect("");
    Serial1.limit = 4096;
    recover(2561);
    return 0;
  }
  if (scenario == "coverage" || scenario == "standby-day") {
    messages::History history;
    messages::SmsService sms(history, "fixture", cellular_board::smsTransport(), true, true);
    cellular_board::attachSms(sms);
    cellular_board::enableSms(true);
    assert(!cellular_board::standbyReady());  // boot in progress
    step(1062, "OK\rOK\rOK\rA7682E\rOK\rOK\r+CME ERROR: 10\r");
    expect("ATE0\rAT+CMEE=1\rAT+CGMM\rAT+CTZR=1\rAT+CPIN?\r");
    assert(cellular_board::snapshot().sim == cellular::Sim::absent);
    assert(cellular_board::standbyReady());
    step(6062);
    expect("AT+CPIN?\r");
    assert(!cellular_board::standbyReady());
    step(6063, "+CPIN: READY\rOK\r+CEREG: 0,2\rOK\r");
    expect("AT+CEREG?\rAT+CPMS?\r");
    assert(!cellular_board::standbyReady());  // configuring SMS
    step(6064, "+CPMS: \"ME\",0,180,\"ME\",0,180,\"ME\",0,180\rOK\r+CMGF: 1\rOK\r"
               "+CNMI: 0,0,0,0,0\rOK\rOK\rOK\r");
    expect("AT+CMGF?\rAT+CNMI?\rAT+CMGF=0\rAT+CNMI=2,1,0,0,0\r");
    assert(!sms.ready() && cellular_board::standbyReady());
    if (scenario == "standby-day") { runDay(sms); return 0; }
    cellular_board::checkCallsAfterWake();
    step(6065); expect("");  // no CLCC until registered
    step(11063); expect("AT+CPIN?\r");
    step(11064, "+CPIN: READY\rOK\r+CEREG: 0,3\rOK\r");
    expect("AT+CEREG?\r");
    assert(cellular_board::standbyReady());
    step(16064); expect("AT+CPIN?\r");
    step(16065, "+CPIN: READY\rOK\r+CEREG: 0,1\rOK\r+CSQ: 19,99\rOK\r");
    expect("AT+CEREG?\rAT+CSQ\rAT+CLCC\r");
    assert(!cellular_board::standbyReady());
    step(16066, "OK\r"); expect("");
    assert(sms.ready() && sms.inboxCheckScheduled());
    assert(cellular_board::standbyReady());  // deferred scan runs on timer
    step(21065); expect("AT+CPIN?\r");
    step(21066, "+CPIN: READY\rOK\r+CEREG: 0,0\rOK\r"); expect("AT+CEREG?\r");
    assert(!sms.ready() && sms.inboxCheckScheduled() && cellular_board::standbyReady());
    step(26066); expect("AT+CPIN?\r");
    step(27566); expect("");
    assert(cellular_board::stopped() && cellular_board::standbyReady());
    step(29566);
    assert(!cellular_board::stopped() && !cellular_board::standbyReady());
    cellular_board::request(false);
    step(29567);
    assert(!cellular_board::standbyReady());
    return 0;
  }
  assert(scenario == "normal" || scenario == "uncertain");
  step(1061, " O");
  expect("");
  step(1062, "K  \r\nOK\rOK\rA7682E\rOK\rOK\r");
  expect("ATE0\rAT+CMEE=1\rAT+CGMM\rAT+CTZR=1\rAT+CPIN?\r");
  step(1063, "+CPIN: READY\rOK\r+CEREG: 0,1\rOK\r+CSQ: 19,99\rOK\r");
  expect("AT+CEREG?\rAT+CSQ\r");
  assert(cellular_board::snapshot().network == cellular::Network::home);
  unsigned before = Serial1.reads;
  step(1064, std::string(257,' '));
  assert(Serial1.reads - before == 256 && cellular_board::standbyBusy());
  step(1065);
  assert(!cellular_board::standbyBusy());
  static int notices = 0;
  cellular_board::attachVoice([](cellular::VoiceObservation) { ++notices; }, nullptr);
  assert(cellular_board::voiceCommand(cellular::PhoneAction::dial, "+1 202-555-0101", 1066));
  expect("ATD+12025550101;\r");
  step(1067, "RING\rOK\r");
  assert(notices == 2);

  messages::History history;
  messages::SmsService sms(history, "fixture", cellular_board::smsTransport());
  assert(sms.setPeer("+12025550101", "2025550101"));
  cellular_board::attachSms(sms);
  cellular_board::enableSms(true);
  step(1070);
  expect("AT+CPMS?\r");
  step(1071, "+CPMS: \"ME\",0,180,\"ME\",0,180,\"ME\",0,180\rOK\r+CMGF: 1\rOK\r"
             "+CNMI: 0,0,0,0,0\rOK\rOK\rOK\r");
  expect("AT+CMGF?\rAT+CNMI?\rAT+CMGF=0\rAT+CNMI=2,1,0,0,0\r");
  assert(sms.ready() && sms.requestSend("+12025550101","hello"));
  assert(!cellular_board::standbyReady());  // pending send owns the next slot
  step(1072);
  expect("AT+CMGS=18\r");
  step(1073,"\r\n");
  expect("");
  if (scenario == "uncertain") {
    Serial1.limit = 5;
    step(1074,"> ");
    expect("00010\x1a");
    step(46074);
    assert(history.entries[0].status == messages::Status::uncertain);
    expect("");
    Serial1.limit = 4096;
    recover(46074);
    return 0;
  }
  step(1074,"> ");
  expect("0001000B912120550501F1000005E8329BFD06\x1a");
  step(1075,"+CMGS: 1\rO");
  step(1076,"K\r");
  assert(history.entries[0].status == messages::Status::sent);
  cellular_board::request(false);
  step(1080);
  expect("AT+CPOF\r");
  step(1081,"NORMAL POWER DOWN\r");
  assert(cellular_board::stopped() && pins == "40- end 41- mode8in ");
}
