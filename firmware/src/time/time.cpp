#include "time.h"

#include <cstring>

namespace {
using clocksvc::Date;
constexpr unsigned daySeconds = 86400;

unsigned daysInMonth(Date date) {
  constexpr unsigned days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (date.month < 1 || date.month > 12) return 0;
  const bool leap = date.year % 4 == 0 && (date.year % 100 != 0 || date.year % 400 == 0);
  return days[date.month - 1] + (date.month == 2 && leap);
}

bool valid(Date date) {
  return date.year >= 1900 && date.year <= 9999 && date.day && date.day <= daysInMonth(date);
}

// Skip whole Gregorian cycles for long intervals. Normal reads stay in this month.
Date advance(Date date, uint64_t days) {
  if (!valid(date)) return {};
  if (!days) return date;
  constexpr unsigned cycleDays = 146097;
  const uint64_t years = days / cycleDays * 400;
  if (years + date.year > 9999) return {};
  date.year += years;
  days %= cycleDays;
  days += date.day - 1;
  while (days >= daysInMonth(date)) {
    days -= daysInMonth(date);
    if (++date.month > 12) {
      date.month = 1;
      if (++date.year > 9999) return {};
    }
  }
  date.day = days + 1;
  return date;
}

int pair(const char* p) {
  if (p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9') return -1;
  return (p[0] - '0') * 10 + p[1] - '0';
}

void digits(char* p, unsigned n) {
  p[0] = '0' + n / 10;
  p[1] = '0' + n % 10;
}
}

namespace clocksvc {
bool parseDate(const char* text, Date& date) {
  if (std::strlen(text) != 10 || text[2] != '/' || text[5] != '/') return false;
  const int day = pair(text), month = pair(text + 3);
  const int century = pair(text + 6), year = pair(text + 8);
  if (day < 1 || month < 1 || century < 0 || year < 0) return false;
  const Date next{uint16_t(century * 100 + year), uint8_t(month), uint8_t(day)};
  if (!valid(next)) return false;
  date = next;
  return true;
}

bool setNetworkTime(Clock& clock, Date utc, unsigned seconds, int offsetMinutes, uint64_t nowMs) {
  if (!valid(utc) || seconds >= daySeconds || offsetMinutes < -1440 || offsetMinutes > 1440)
    return false;
  int local = static_cast<int>(seconds) + offsetMinutes * 60;
  if (local < 0) {
    local += daySeconds;
    if (--utc.day == 0) {
      if (--utc.month == 0) {
        utc.month = 12;
        --utc.year;
      }
      utc.day = daysInMonth(utc);
    }
  } else if (local >= static_cast<int>(daySeconds)) {
    local -= daySeconds;
    utc = advance(utc, 1);
  }
  if (!valid(utc)) return false;
  clock.setAtMs = nowMs;
  clock.date = utc;
  clock.secondsOfDay = local;
  clock.offsetMinutes = offsetMinutes;
  clock.valid = clock.fromNetwork = true;
  return true;
}

bool setTime(Clock& clock, const char* text, uint64_t nowMs) {
  if (std::strlen(text) != 5 || text[2] != ':') return false;
  const int hour = pair(text), minute = pair(text + 3);
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
  clock = {};
  clock.setAtMs = nowMs;
  clock.secondsOfDay = hour * 3600 + minute * 60;
  clock.valid = true;
  return true;
}

Date read(const Clock& clock, uint64_t nowMs, char (&time)[textCapacity]) {
  if (!clock.valid || nowMs < clock.setAtMs) {
    std::strcpy(time, "--:--");
    return {};
  }
  const uint64_t seconds = (nowMs - clock.setAtMs) / 1000 + clock.secondsOfDay;
  const unsigned minutes = (seconds % daySeconds) / 60;
  digits(time, minutes / 60);
  time[2] = ':';
  digits(time + 3, minutes % 60);
  time[5] = '\0';
  return advance(clock.date, seconds / daySeconds);
}

void formatDate(Date date, char (&text)[dateCapacity]) {
  if (!valid(date)) {
    text[0] = '\0';
    return;
  }
  digits(text, date.day);
  text[2] = text[5] = '/';
  digits(text + 3, date.month);
  digits(text + 6, date.year / 100);
  digits(text + 8, date.year % 100);
  text[10] = '\0';
}

const char* weekday(Date date) {
  if (!valid(date)) return "";
  // Gregorian weekday with January and February in the previous year.
  static const unsigned shift[] = {0,3,2,5,0,3,5,1,4,6,2,4};
  static const char* const names[] = {"Sunday", "Monday", "Tuesday", "Wednesday",
                                     "Thursday", "Friday", "Saturday"};
  const unsigned y = date.year - (date.month < 3);
  return names[(y + y / 4 - y / 100 + y / 400 + shift[date.month - 1] + date.day) % 7];
}

void shortDate(Date date, char (&text)[shortCapacity]) {
  static const char months[][4] = {"Jan","Feb","Mar","Apr","May","Jun",
                                   "Jul","Aug","Sep","Oct","Nov","Dec"};
  if (!valid(date)) {
    std::strcpy(text, "-- ---");
    return;
  }
  digits(text, date.day);
  text[2] = ' ';
  std::memcpy(text + 3, months[date.month - 1], 4);
}
}
