#pragma once
#include <stdint.h>

namespace cellular {
// Non-owning binding for the single controller. Commands and submit PDUs
// are written once. A short write must never trigger an automatic resend.
struct ModemPort {
  void (*open)();
  void (*close)();
  void (*key)(bool down);
  int (*available)();
  int (*read)();
  void (*write)(const char* text, uint8_t terminator);
  uint32_t (*now)();
  void (*overflow)(uint32_t count);
};
constexpr unsigned maxBytesPerPoll = 256;
}
