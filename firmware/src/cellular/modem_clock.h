#pragma once

#include <cstdint>

namespace cellular {
struct ModemClock {
  unsigned year;
  unsigned month;
  unsigned day;
  unsigned secondsOfDay;
  int offsetMinutes;
};

// Full carrier notices only. Keep UTC and the signed offset together.
bool decodeNetworkTime(const char* notice, ModemClock& utc);

// A valid RTC reply says nothing about when the modem last synchronized.

bool decodeModemClock(const char* reply, uint32_t startedMs, uint32_t receivedMs,
                      ModemClock& result);
}
