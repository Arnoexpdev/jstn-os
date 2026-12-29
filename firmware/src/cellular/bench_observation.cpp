#include "bench_observation.h"

#include <cstring>

namespace {
bool field(const char*& pointer, uint8_t& output) {
  while (*pointer == ' ') ++pointer;
  unsigned value = 0;
  unsigned digits = 0;
  while (*pointer >= '0' && *pointer <= '9') {
    if (++digits > 3) return false;
    value = 10 * value + static_cast<unsigned>(*pointer++ - '0');
  }
  while (*pointer == ' ') ++pointer;
  if (!digits || value > 255) return false;
  output = static_cast<uint8_t>(value);
  return true;
}

// Skip one optional field, including quoted alpha tags containing commas.
bool skipField(const char*& p) {
  while (*p == ' ') ++p;
  if (*p == '"') {
    ++p;
    while (*p && *p != '"') ++p;
    if (!*p) return false;
    ++p;
    while (*p == ' ') ++p;
  } else {
    while (*p && *p != ',') ++p;
  }
  return !*p || *p == ',';
}

void readCaller(const char* p, cellular::VoiceObservation& result, unsigned optionalFields) {
  while (*p == ' ') ++p;
  if (*p++ != '"') return;
  const char* start = p;
  while (*p && *p != '"') ++p;
  const char* end = p;
  if (!*p) return;
  ++p;
  while (*p == ' ') ++p;
  uint8_t type;
  if (*p++ != ',' || !field(p, type)) return;
  // CLIP has subaddress, subtype and alpha. CLCC has alpha and priority.
  for (unsigned i = 0; i < optionalFields && *p; ++i) {
    if (*p++ != ',' || !skipField(p)) return;
  }
  if (*p) {
    uint8_t validity;
    if (*p++ != ',' || !field(p, validity) || *p) return;
    result.withheld = validity == 1;
    if (validity != 0) return;
  }
  const bool plus = start != end && *start == '+';
  if (plus) ++start;
  const size_t offset = plus || type == 145 ? 1 : 0;
  const size_t length = static_cast<size_t>(end - start);
  if (!length || length + offset >= sizeof(result.number)) return;
  for (const char* digit = start; digit != end; ++digit) {
    if (*digit < '0' || *digit > '9') return;
  }
  if (offset) result.number[0] = '+';
  std::memcpy(result.number + offset, start, length);
}
}

namespace cellular {
uint8_t wakeActivity(const WakeSample& before, const WakeSample& after) {
  uint8_t activity = 0;
  if (before.riActive || after.riActive || before.riEdges != after.riEdges) activity |= riActivity;
  if (before.keypadActive || after.keypadActive || before.keypadEdges != after.keypadEdges) {
    activity |= keypadActivity;
  }
  return activity;
}

VoiceObservation classifyVoice(const char* line) {
  VoiceObservation result;
  if (!line) return result;
  if (std::strcmp(line, "RING") == 0 || std::strcmp(line, "+CRING: VOICE") == 0) {
    result.event = VoiceEvent::ring;
  } else if (std::strcmp(line, "NO CARRIER") == 0 ||
             std::strncmp(line, "VOICE CALL: END:", sizeof("VOICE CALL: END:") - 1) == 0) {
    result.event = VoiceEvent::ended;
  } else if (std::strcmp(line, "BUSY") == 0) {
    result.event = VoiceEvent::busy;
  } else if (std::strcmp(line, "NO ANSWER") == 0) {
    result.event = VoiceEvent::noAnswer;
  } else if (std::strcmp(line, "NO DIALTONE") == 0) {
    result.event = VoiceEvent::noDialTone;
  } else if (std::strncmp(line, "+CLIP:", 6) == 0) {
    result.event = VoiceEvent::callerId;
    result.incoming = true;
    readCaller(line + 6, result, 3);
  } else if (std::strncmp(line, "+CLCC:", 6) == 0) {
    const char* next = line + 6;
    uint8_t values[5];
    for (unsigned i = 0; i < 5; ++i) {
      if (!field(next, values[i]) || (i < 4 && *next++ != ',')) {
        result.event = VoiceEvent::malformed;
        return result;
      }
    }
    if (values[0] == 0 || values[1] > 1 || values[4] > 1 || (*next != '\0' && *next != ',')) {
      result.event = VoiceEvent::malformed;
      return result;
    }
    if (values[3] != 0) return result;
    constexpr VoiceEvent states[] = {VoiceEvent::active, VoiceEvent::held, VoiceEvent::dialing,
                                     VoiceEvent::alerting, VoiceEvent::incoming, VoiceEvent::waiting};
    if (values[2] >= sizeof(states) / sizeof(states[0])) {
      result.event = VoiceEvent::malformed;
      return result;
    }
    result.event = states[values[2]];
    result.index = values[0];
    result.incoming = values[1] == 1;
    if (*next == ',') readCaller(next + 1, result, 2);
  }
  return result;
}
}
