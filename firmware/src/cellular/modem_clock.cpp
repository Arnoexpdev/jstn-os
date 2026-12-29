#include "modem_clock.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {
constexpr char prefix[] = "+CCLK: \"";
constexpr uint32_t responseLimitMs = 9000;
constexpr unsigned monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

bool digits(const char* value) {
  return value[0] >= '0' && value[0] <= '9' && value[1] >= '0' && value[1] <= '9';
}

unsigned pair(const char* value) {
  return 10 * (value[0] - '0') + (value[1] - '0');
}
}

namespace cellular {
bool decodeModemClock(const char* reply, uint32_t startedMs, uint32_t receivedMs,
                      ModemClock& result) {
  if (receivedMs - startedMs > responseLimitMs ||
      std::strncmp(reply, prefix, sizeof(prefix) - 1) != 0) return false;

  const char* value = reply + sizeof(prefix) - 1;
  if (std::strlen(value) != 21 || value[2] != '/' || value[5] != '/' ||
      value[8] != ',' || value[11] != ':' || value[14] != ':' ||
      (value[17] != '+' && value[17] != '-') || value[20] != '"') return false;

  for (unsigned index : {0u, 3u, 6u, 9u, 12u, 15u, 18u}) {
    if (!digits(value + index)) return false;
  }

  const unsigned year = 2000 + pair(value);
  const unsigned month = pair(value + 3);
  const unsigned day = pair(value + 6);
  const unsigned hour = pair(value + 9);
  const unsigned minute = pair(value + 12);
  const unsigned second = pair(value + 15);
  const unsigned offset = pair(value + 18);
  if (month < 1 || month > 12 || day < 1 || hour > 23 || minute > 59 ||
      second > 59 || offset > 96) return false;

  const unsigned days = monthDays[month - 1] + (month == 2 && year % 4 == 0);
  if (day > days) return false;

  const int offsetMinutes = static_cast<int>(offset) * 15;
  result = {year, month, day, hour * 3600 + minute * 60 + second,
            value[17] == '-' ? -offsetMinutes : offsetMinutes};
  return true;
}

bool decodeNetworkTime(const char* notice, ModemClock& utc) {
  constexpr char networkPrefix[] = "+CTZV: ";
  if (std::strncmp(notice, networkPrefix, sizeof(networkPrefix) - 1) != 0) return false;
  const char* fields = notice + sizeof(networkPrefix) - 1;
  const size_t length = std::strlen(fields);
  if ((length != 21 && length != 23) || fields[3] != ',') return false;
  if (length == 23 && (fields[21] != ',' || fields[22] < '0' || fields[22] > '2')) {
    return false;
  }
  char reply[sizeof(prefix) + 22];
  std::snprintf(reply, sizeof(reply), "+CCLK: \"%.17s%.3s\"", fields + 4, fields);
  return decodeModemClock(reply, 0, 0, utc);
}
}
