#pragma once

#include <stdint.h>

namespace clocksvc {
struct Date {
  uint16_t year;
  uint8_t month;
  uint8_t day;
};

// Local calendar anchor. A zero date means only the time was set.
struct Clock {
  uint64_t setAtMs = 0;
  unsigned secondsOfDay = 0;
  Date date{};
  int16_t offsetMinutes = 0;
  bool valid = false;
  bool fromNetwork = false;
};

constexpr unsigned textCapacity = 6;
constexpr unsigned dateCapacity = 11;
constexpr unsigned shortCapacity = 7;

bool parseDate(const char* text, Date& date);
bool setNetworkTime(Clock& clock, Date utc, unsigned seconds, int offsetMinutes, uint64_t nowMs);
bool setTime(Clock& clock, const char* text, uint64_t nowMs);
Date read(const Clock& clock, uint64_t nowMs, char (&time)[textCapacity]);
void formatDate(Date date, char (&text)[dateCapacity]);
const char* weekday(Date date);
void shortDate(Date date, char (&text)[shortCapacity]);
}
