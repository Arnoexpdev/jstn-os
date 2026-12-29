#pragma once

#include <stdint.h>

namespace cellular {
struct WakeSample {
  uint32_t riEdges = 0;
  uint32_t keypadEdges = 0;
  bool riActive = false;
  bool keypadActive = false;
};

// Edge counts are monotonic. Comparison alone also works on counter wrap,
// except that a complete 32-bit cycle between readings cannot be observed.
uint8_t wakeActivity(const WakeSample& before, const WakeSample& after);
constexpr uint8_t riActivity = 1;
constexpr uint8_t keypadActivity = 2;

enum class VoiceEvent {
  ignored, malformed, ring, active, held, dialing, alerting, incoming,
  waiting, ended, busy, noAnswer, noDialTone, callerId
};

struct VoiceObservation {
  VoiceEvent event = VoiceEvent::ignored;
  uint8_t index = 0;
  bool incoming = false;
  // Transient screen data. Never include these fields in modem diagnostics.
  char number[21]{};
  bool withheld = false;
};

// A malformed optional address must not discard an otherwise valid call state.
VoiceObservation classifyVoice(const char* line);
}
