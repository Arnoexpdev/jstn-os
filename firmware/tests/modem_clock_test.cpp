#include "../src/cellular/modem_clock.h"

#include <cassert>

int main() {
  cellular::ModemClock reading{};
  const char valid[] = "+CCLK: \"24/02/29,23:59:58+22\"";
  assert(cellular::decodeModemClock(valid, UINT32_MAX - 99, 100, reading));
  assert(reading.year == 2024 && reading.month == 2 && reading.day == 29);
  assert(reading.secondsOfDay == 86398 && reading.offsetMinutes == 330);
  assert(!cellular::decodeModemClock(valid, UINT32_MAX - 99, 8901, reading));
  assert(!cellular::decodeModemClock(valid, 100, 99, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"25/02/29,23:59:58+22\"", 0, 1, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"24/04/31,23:59:58+22\"", 0, 1, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"24/00/01,23:59:58+22\"", 0, 1, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"24/02/29,24:59:58+22\"", 0, 1, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"24/02/29,23:59:60+22\"", 0, 1, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"24/02/29,23:59:58+97\"", 0, 1, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"24/02/29,23:59:58\"", 0, 1, reading));
  assert(!cellular::decodeModemClock("+CCLK: \"24/02/29,23:59:58+2X\"", 0, 1, reading));
  assert(reading.secondsOfDay == 86398 && reading.offsetMinutes == 330);
  assert(cellular::decodeModemClock("+CCLK: \"24/03/01,00:00:00-14\"", 0, 9000, reading));
  assert(reading.secondsOfDay == 0 && reading.offsetMinutes == -210);

  cellular::ModemClock utc{};
  assert(cellular::decodeNetworkTime("+CTZV: +22,26/12/16,20:40:59", utc));
  assert(utc.year == 2026 && utc.month == 12 && utc.day == 16);
  assert(utc.secondsOfDay == 20 * 3600 + 40 * 60 + 59 && utc.offsetMinutes == 330);
  assert(cellular::decodeNetworkTime("+CTZV: -14,26/12/16,01:30:00,1", utc));
  assert(utc.secondsOfDay == 5400 && utc.offsetMinutes == -210);
  assert(!cellular::decodeNetworkTime("+CTZV: +22", utc));
  assert(!cellular::decodeNetworkTime("+CTZV: +22,26/12/16,20:40:59,3", utc));
  assert(!cellular::decodeNetworkTime("+CTZV: +22,26/02/29,20:40:59", utc));
}
