#include "cellular.h"

#include <cstdio>
#include <cstring>

namespace {
const char* payload(const char* line, const char* prefix) {
  const size_t length = std::strlen(prefix);
  if (std::strncmp(line, prefix, length) != 0) {
    return nullptr;
  }
  line += length;
  while (*line == ' ') {
    ++line;
  }
  return line;
}

bool reached(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}
}

namespace cellular {
bool registered(Network network) {
  return network == Network::home || network == Network::roaming;
}

int8_t bars(const Snapshot& snapshot) {
  if (!registered(snapshot.network) || snapshot.rssi < 0 || snapshot.rssi > 31) {
    return -1;
  }
  return (snapshot.rssi * 5 + 30) / 31;
}

const char* label(Modem modem) {
  switch (modem) {
    case Modem::off: return "Off";
    case Modem::starting: return "Starting";
    case Modem::ready: return "A7682E";
    case Modem::unavailable: return "Unavailable";
  }
  return "Unavailable";
}

const char* label(Sim sim) {
  switch (sim) {
    case Sim::unknown: return "Unknown";
    case Sim::absent: return "Absent";
    case Sim::locked: return "Locked";
    case Sim::unreadable: return "Unreadable";
    case Sim::ready: return "Ready";
  }
  return "Unknown";
}

const char* label(Network network) {
  switch (network) {
    case Network::unknown: return "Unknown";
    case Network::unregistered: return "Unregistered";
    case Network::searching: return "Searching";
    case Network::denied: return "Denied";
    case Network::home: return "Registered";
    case Network::roaming: return "Roaming";
  }
  return "Unknown";
}

void Session::enable(uint32_t now) {
  if (!stopped()) {
    return;
  }
  snapshot_ = {};
  snapshot_.modem = Modem::starting;
  bootAt_ = now;
  transport_.key(false);
  transport_.power(true);
  step_ = Step::rail;
  deadline_ = now + 10;
}

void Session::disable(uint32_t now) {
  const bool ready = snapshot_.modem == Modem::ready;
  snapshot_ = {};
  if (stopped() || step_ == Step::stopping) {
    return;
  }
  if (ready) {
    // Allow the module to finish its own shutdown before cutting its rail.
    command(Step::stopping, "AT+CPOF", now, 10000);
  } else {
    powerOff();
  }
}

bool Session::responseExpired(uint32_t now) const {
  return step_ >= Step::echo && step_ <= Step::signal && reached(now, deadline_);
}

bool Session::probeRetryDue(uint32_t now) const {
  return step_ == Step::probe && reached(now, deadline_);
}

bool Session::serialWindow() const {
  return step_ == Step::between;
}

void Session::restart() {
  powerOff();
  snapshot_ = {};
}

bool Session::stopped() const {
  return step_ == Step::idle;
}

void Session::powerOff() {
  transport_.key(false);
  transport_.power(false);
  step_ = Step::idle;
}

void Session::unavailable() {
  powerOff();
  snapshot_ = {};
  snapshot_.modem = Modem::unavailable;
}

void Session::command(Step step, const char* text, uint32_t now, uint32_t duration) {
  step_ = step;
  deadline_ = now + duration;
  transport_.send(text);
}

void Session::wait(uint32_t now) {
  step_ = Step::between;
  deadline_ = now + 5000;
}

void Session::tick(uint32_t now) {
  if (stopped() || !reached(now, deadline_)) {
    return;
  }
  switch (step_) {
    case Step::rail:
      transport_.key(true);
      step_ = Step::pulse;
      deadline_ = now + 50;
      break;
    case Step::pulse:
      transport_.key(false);
      step_ = Step::bootWait;
      deadline_ = now + 1000;
      break;
    case Step::bootWait:
      command(Step::probe, "AT", now, 700);
      break;
    case Step::between:
      sim_ = Sim::unknown;
      command(Step::sim, "AT+CPIN?", now);
      break;
    case Step::stopping:
      powerOff();
      break;
    default:
      complete(false, now);
      break;
  }
}

void Session::line(const char* line, uint32_t now) {
  if (step_ == Step::stopping) {
    if (std::strcmp(line, "NORMAL POWER DOWN") == 0) {
      powerOff();
    }
    return;
  }
  if (step_ == Step::idle || step_ == Step::rail || step_ == Step::pulse ||
      step_ == Step::bootWait || step_ == Step::between) {
    return;
  }
  if (step_ == Step::model) {
    const char* model = payload(line, "+CGMM:");
    if (model == nullptr) {
      model = line;
    }
    verifiedModel_ = verifiedModel_ || std::strstr(model, "A7682E") != nullptr;
  } else if (step_ == Step::sim) {
    if (const char* value = payload(line, "+CPIN:")) {
      if (std::strcmp(value, "READY") == 0) {
        sim_ = Sim::ready;
      } else if (std::strstr(value, "PIN") != nullptr || std::strstr(value, "PUK") != nullptr) {
        sim_ = Sim::locked;
      } else {
        sim_ = Sim::unreadable;
      }
    }
  } else if (step_ == Step::registration) {
    if (const char* value = payload(line, "+CEREG:")) {
      int stat = -1;
      // The query has a reporting mode before the registration status.
      if (std::sscanf(value, "%*u , %d", &stat) == 1) {
        switch (stat) {
          case 0: network_ = Network::unregistered; break;
          case 1: network_ = Network::home; break;
          case 2: network_ = Network::searching; break;
          case 3: network_ = Network::denied; break;
          case 5: network_ = Network::roaming; break;
          default: network_ = Network::unknown; break;
        }
      }
    }
  } else if (step_ == Step::signal) {
    if (const char* value = payload(line, "+CSQ:")) {
      int strength = -1;
      int quality = -1;
      if (std::sscanf(value, "%d , %d", &strength, &quality) == 2 &&
          strength >= 0 && strength <= 31) {
        rssi_ = static_cast<int8_t>(strength);
      }
    }
  }

  if (std::strcmp(line, "OK") == 0) {
    complete(true, now);
  } else if (const char* error = payload(line, "+CME ERROR:")) {
    if (step_ == Step::sim) {
      sim_ = (std::strcmp(error, "10") == 0 || std::strcmp(error, "SIM not inserted") == 0)
                 ? Sim::absent : Sim::unreadable;
      int code = -1;
      std::sscanf(error, "%d", &code);
      if ((code >= 5 && code <= 7) || code == 11 || code == 12 || code == 17 || code == 18 ||
          std::strstr(error, "PIN") != nullptr || std::strstr(error, "PUK") != nullptr) {
        sim_ = Sim::locked;
      }
    }
    complete(false, now);
  } else if (std::strcmp(line, "ERROR") == 0) {
    complete(false, now);
  }
}

void Session::complete(bool ok, uint32_t now) {
  switch (step_) {
    case Step::probe:
      if (ok) {
        command(Step::echo, "ATE0", now);
      } else if (now - bootAt_ < 18000) {
        command(Step::probe, "AT", now, 700);
      } else {
        unavailable();
      }
      break;
    case Step::echo:
      command(Step::errors, "AT+CMEE=1", now);
      break;
    case Step::errors:
      verifiedModel_ = false;
      command(Step::model, "AT+CGMM", now);
      break;
    case Step::model:
      if (!ok || !verifiedModel_) {
        unavailable();
        break;
      }
      snapshot_.modem = Modem::ready;
      if (reportTime_) {
        command(Step::timeReporting, "AT+CTZR=1", now, 9000);
        break;
      }
      // A modem that does not support time reporting can still provide calls and SMS.
      // Fall through to the SIM check for sessions that skip time reporting.
      // fall through
    case Step::timeReporting:
      sim_ = Sim::unknown;
      command(Step::sim, "AT+CPIN?", now);
      break;
    case Step::sim:
      snapshot_.sim = !ok && sim_ == Sim::ready ? Sim::unknown : sim_;
      if (ok && sim_ == Sim::ready) {
        network_ = Network::unknown;
        command(Step::registration, "AT+CEREG?", now);
      } else {
        snapshot_.network = Network::unknown;
        snapshot_.rssi = -1;
        wait(now);
      }
      break;
    case Step::registration:
      snapshot_.network = ok ? network_ : Network::unknown;
      if (registered(snapshot_.network)) {
        rssi_ = -1;
        command(Step::signal, "AT+CSQ", now);
      } else {
        snapshot_.rssi = -1;
        wait(now);
      }
      break;
    case Step::signal:
      snapshot_.rssi = ok ? rssi_ : -1;
      wait(now);
      break;
    default:
      break;
  }
}
}
