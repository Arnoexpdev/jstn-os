#ifdef ATLAS_CELLULAR_LIVE_FIXTURE
#include "live_fixture.h"

#include <Arduino.h>
#include <cstdio>
#include <cstring>

#include "../platform/board.h"
#include "bench_observation.h"
#include "cellular.h"

namespace {
enum class Request {
  none, firmware, operatorName, smsRead, smsSet, sleepRead, sleepSet,
  calls, answer, hangup, mute, gain, restoreSleep, restoreSms
};

constexpr unsigned lineSize = 180;
char line[lineSize];
unsigned length = 0;
bool overflow = false;
bool directSmsPayload = false;
bool manual = false;
bool incoming = false;
bool callSeen = false;
bool smsSaved = false;
bool sleepSaved = false;
bool sleepApplied = false;
bool finish = false;
int oldSms[5]{};
int oldSleep = 0;
uint32_t notBefore = 0;
uint32_t deadline = 0;
Request pending = Request::none;

void sendAt(const char* command) {
  Serial1.print(command);
  Serial1.print('\r');
}

void power(bool enabled) {
  if (enabled) {
    pinMode(board::cellularDtr, OUTPUT);
    digitalWrite(board::cellularDtr, LOW);
    Serial1.setRxBufferSize(4096);
    Serial1.begin(115200, SERIAL_8N1, board::cellularUartRx, board::cellularUartTx);
    digitalWrite(board::cellularEnable, HIGH);
  } else {
    Serial1.end();
    digitalWrite(board::cellularEnable, LOW);
    pinMode(board::cellularDtr, INPUT);
  }
}

void key(bool active) {
  digitalWrite(board::cellularPowerKey, active ? HIGH : LOW);
}

cellular::Session modem({power, key, sendAt});

void issue(Request request, const char* text, uint32_t now) {
  pending = request;
  deadline = now + (request == Request::answer ? 15000 : 3000);
  sendAt(text);
}

void releaseModem(uint32_t now) {
  if (callSeen || incoming) {
    callSeen = false;
    incoming = false;
    issue(Request::hangup, "ATH", now);
  } else if (sleepSaved) {
    char command[24];
    std::snprintf(command, sizeof(command), "AT+CSCLK=%d", oldSleep);
    sleepSaved = false;
    sleepApplied = false;
    issue(Request::restoreSleep, command, now);
  } else if (smsSaved) {
    char command[40];
    std::snprintf(command, sizeof(command), "AT+CNMI=%d,%d,%d,%d,%d",
                  oldSms[0], oldSms[1], oldSms[2], oldSms[3], oldSms[4]);
    smsSaved = false;
    issue(Request::restoreSms, command, now);
  } else {
    manual = false;
    finish = false;
    modem.disable(now);
  }
}

void reportNumber(const char* label, const char* text, const char* prefix) {
  if (std::strncmp(text, prefix, std::strlen(prefix)) != 0) return;
  unsigned value = 0;
  if (std::sscanf(text + std::strlen(prefix), "%u", &value) == 1 && value <= 255) {
    Serial.printf("%s=%u\n", label, value);
  }
}

void observe(const char* text, uint32_t now) {
  if (directSmsPayload) {
    directSmsPayload = false;
    return;
  }
  if (std::strncmp(text, "+CMT:", 5) == 0 || std::strncmp(text, "+CDS:", 5) == 0) {
    directSmsPayload = true;
    return;
  }
  if (std::strncmp(text, "+CMTI:", 6) == 0) {
    Serial.println("sms indication=stored");
    return;
  }
  const auto event = cellular::classifyVoice(text);
  if (event.event != cellular::VoiceEvent::ignored && event.event != cellular::VoiceEvent::malformed) {
    using cellular::VoiceEvent;
    if (event.event == VoiceEvent::ring || event.event == VoiceEvent::incoming ||
        event.event == VoiceEvent::waiting) incoming = true;
    if (event.event == VoiceEvent::active || event.event == VoiceEvent::held) {
      callSeen = true;
      incoming = false;
    }
    if (event.event == VoiceEvent::ended || event.event == VoiceEvent::busy ||
        event.event == VoiceEvent::noAnswer) {
      callSeen = false;
      incoming = false;
    }
    Serial.printf("live voice=%u index=%u inbound=%d\n", static_cast<unsigned>(event.event),
                  static_cast<unsigned>(event.index), event.incoming);
  }
  if (!manual) {
    modem.line(text, now);
    return;
  }

  switch (pending) {
    case Request::smsRead: {
      int flags[5];
      if (std::sscanf(text, "+CNMI: %d,%d,%d,%d,%d", &flags[0], &flags[1], &flags[2],
                      &flags[3], &flags[4]) == 5) {
        smsSaved = true;
        for (unsigned i = 0; i < 5; ++i) {
          if (flags[i] < 0 || flags[i] > 9) smsSaved = false;
          oldSms[i] = flags[i];
        }
      }
      break;
    }
    case Request::sleepRead:
      if (std::sscanf(text, "+CSCLK: %d", &oldSleep) == 1) {
        sleepSaved = oldSleep >= 0 && oldSleep <= 2;
      }
      break;
    case Request::firmware: {
      const char* version = text;
      if (std::strncmp(version, "+CGMR:", 6) == 0) version += 6;
      while (*version == ' ') ++version;
      const size_t size = std::strspn(version,
          "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_.-");
      if (size >= 5 && size <= 64 && version[size] == '\0') Serial.printf("modem firmware=%s\n", version);
      break;
    }
    case Request::operatorName:
      if (std::strncmp(text, "+COPS:", 6) == 0) Serial.println(text);
      break;
    case Request::mute: reportNumber("call mute", text, "+CMUT:"); break;
    case Request::gain: reportNumber("call gain", text, "+CLVL:"); break;
    default: break;
  }

  const bool ok = std::strcmp(text, "OK") == 0;
  const bool error = std::strcmp(text, "ERROR") == 0 || std::strncmp(text, "+CME ERROR:", 11) == 0;
  if (pending == Request::none || (!ok && !error)) return;
  const auto completed = pending;
  pending = Request::none;
  Serial.printf("at request=%u result=%s\n", static_cast<unsigned>(completed), ok ? "ok" : "error");
  if (completed == Request::smsRead && ok && smsSaved) issue(Request::smsSet, "AT+CNMI=2,1,0,0,0", now);
  if (completed == Request::sleepRead && ok && sleepSaved) issue(Request::sleepSet, "AT+CSCLK=1", now);
  if (completed == Request::sleepSet) sleepApplied = ok;
  if (completed == Request::answer && ok) incoming = false;
}
}

namespace cellular_fixture {
void setup() {
  pinMode(board::cellularEnable, OUTPUT);
  digitalWrite(board::cellularEnable, LOW);
  pinMode(board::cellularPowerKey, OUTPUT);
  key(false);
}

bool standbyReady() { return manual && sleepApplied && pending == Request::none && !finish; }

void permitSleep(bool enabled) {
  if (!sleepApplied) return;
  digitalWrite(board::cellularDtr, enabled ? HIGH : LOW);
  if (!enabled) notBefore = millis() + 150;
}

bool command(const char* name) {
  if (name[0] == '\0' || name[1] != '\0' || !std::strchr("mvnDwaxsuGq", name[0])) return false;
  const uint32_t now = millis();
  if (name[0] == 'm') {
    if (modem.stopped()) modem.enable(now);
    return true;
  }
  if (name[0] == 'q') {
    if (!manual) modem.disable(now);
    else {
      permitSleep(false);
      finish = true;
    }
    return true;
  }
  const auto& snapshot = modem.snapshot();
  if (!modem.serialWindow() || !cellular::registered(snapshot.network) ||
      pending != Request::none || finish || static_cast<int32_t>(now - notBefore) < 0) {
    Serial.println("modem command unavailable");
    return true;
  }
  manual = true;
  switch (name[0]) {
    case 'v': issue(Request::firmware, "AT+CGMR", now); break;
    case 'w': issue(Request::operatorName, "AT+COPS?", now); break;
    case 'n':
      if (!smsSaved) issue(Request::smsRead, "AT+CNMI?", now);
      break;
    case 'D':
      if (!sleepSaved) issue(Request::sleepRead, "AT+CSCLK?", now);
      break;
    case 'a':
      if (incoming) issue(Request::answer, "ATA", now);
      break;
    case 'x':
      if (incoming || callSeen) issue(Request::hangup, "ATH", now);
      break;
    case 's': issue(Request::calls, "AT+CLCC", now); break;
    case 'u': issue(Request::mute, "AT+CMUT?", now); break;
    case 'G': issue(Request::gain, "AT+CLVL?", now); break;
  }
  return true;
}

void poll() {
  const uint32_t now = millis();
  for (unsigned i = 0; i < 256 && !modem.stopped() && Serial1.available(); ++i) {
    const char value = static_cast<char>(Serial1.read());
    if (value == '\r' || value == '\n') {
      if (length && !overflow) {
        line[length] = '\0';
        observe(line, now);
      }
      length = 0;
      overflow = false;
    } else if (length < sizeof(line) - 1) {
      line[length++] = value;
    } else {
      overflow = true;
    }
  }
  if (pending != Request::none && static_cast<int32_t>(now - deadline) >= 0) {
    Serial.printf("at request=%u result=timeout\n", static_cast<unsigned>(pending));
    pending = Request::none;
  }
  if (finish && pending == Request::none && static_cast<int32_t>(now - notBefore) >= 0) releaseModem(now);
  if (!manual) modem.tick(now);
  static cellular::Snapshot previous;
  const auto snapshot = modem.snapshot();
  if (snapshot.modem != previous.modem || snapshot.sim != previous.sim ||
      snapshot.network != previous.network) {
    Serial.printf("modem=%s sim=%s network=%s\n", cellular::label(snapshot.modem),
                  cellular::label(snapshot.sim), cellular::label(snapshot.network));
    previous = snapshot;
  }
}
}
#endif
