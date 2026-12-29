#pragma once

#include <stdint.h>

namespace cellular {
enum class Modem { off, starting, ready, unavailable };
enum class Sim { unknown, absent, locked, unreadable, ready };
enum class Network { unknown, unregistered, searching, denied, home, roaming };

struct Snapshot {
  Modem modem = Modem::off;
  Sim sim = Sim::unknown;
  Network network = Network::unknown;
  int8_t rssi = -1;
};

bool registered(Network network);
int8_t bars(const Snapshot& snapshot);
const char* label(Modem modem);
const char* label(Sim sim);
const char* label(Network network);

struct Transport {
  void (*power)(bool);
  void (*key)(bool);
  void (*send)(const char*);
};

class Session {
 public:
  explicit Session(Transport transport, bool reportTime = false)
      : transport_(transport), reportTime_(reportTime) {}
  void enable(uint32_t now);
  void disable(uint32_t now);
  void tick(uint32_t now);
  void line(const char* line, uint32_t now);
  bool stopped() const;
  bool serialWindow() const;
  bool responseExpired(uint32_t now) const;
  bool probeRetryDue(uint32_t now) const;
  void restart();
  const Snapshot& snapshot() const { return snapshot_; }

 private:
  enum class Step { idle, rail, pulse, bootWait, probe, echo, errors, model,
                    timeReporting, sim, registration, signal, between, stopping };
  void command(Step step, const char* text, uint32_t now, uint32_t duration = 1500);
  void complete(bool ok, uint32_t now);
  void wait(uint32_t now);
  void unavailable();
  void powerOff();

  Transport transport_;
  bool reportTime_;
  Snapshot snapshot_;
  Step step_ = Step::idle;
  uint32_t bootAt_ = 0;
  uint32_t deadline_ = 0;
  bool verifiedModel_ = false;
  Sim sim_ = Sim::unknown;
  Network network_ = Network::unknown;
  int8_t rssi_ = -1;
};
}
