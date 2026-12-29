#pragma once
#include "model.h"
#include <cstdlib>
#include <cmath>

namespace maps {
// Consume complete, checksum-verified GGA sentences. Invalid fixes revoke the
// previous position immediately. Silence is handled by the service's age limit.
class Nmea {
  char line[112]{};
  unsigned used = 0;
  static int digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  }
  static bool degrees(const char* field, const char* sign, bool lat, int32_t& out) {
    const unsigned digits = lat ? 4 : 5;
    if (!*sign || sign[1] || std::strspn(field, "0123456789") != digits || field[digits] != '.' ||
        !field[digits + 1] || field[digits + 1 + std::strspn(field + digits + 1, "0123456789")])
      return false;
    const double raw = std::strtod(field, nullptr);
    const int deg = int(raw / 100);
    const double minutes = raw - 100 * deg;
    if (minutes >= 60 || deg > (lat ? 90 : 180)) return false;
    out = int32_t((deg + minutes / 60) * 1e6 + 0.5);
    if (*sign == (lat ? 'S' : 'W'))
      out = -out;
    else if (*sign != (lat ? 'N' : 'E'))
      return false;
    return true;
  }

 public:
  bool feed(char c, uint32_t now, Fix& fix) {
    if (c == '$') {
      used = 1;
      line[0] = c;
      return false;
    }
    if (!used || c == '\r') return false;
    if (c != '\n') {
      if (used + 1 < sizeof(line))
        line[used++] = c;
      else
        used = 0;
      return false;
    }
    line[used] = 0;
    used = 0;
    char* star = std::strchr(line, '*');
    if (!star || std::strlen(star) != 3 || digit(star[1]) < 0 || digit(star[2]) < 0) return false;
    int sum = 0;
    for (char* p = line + 1; p < star; ++p) sum ^= *p;
    if (sum != digit(star[1]) * 16 + digit(star[2])) return false;
    *star = 0;
    char* f[9] = {line};
    for (int i = 1; i < 9; ++i) {
      auto* comma = std::strchr(f[i - 1], ',');
      if (!comma) return false;
      *comma = 0;
      f[i] = comma + 1;
    }
    if (std::strlen(line) != 6 || std::strcmp(line + 3, "GGA")) return false;
    Point p{};
    if (std::strlen(f[6]) != 1 || !std::strchr("1245", *f[6]) || std::strlen(f[7]) > 2 || !*f[7] ||
        f[7][std::strspn(f[7], "0123456789")] || !degrees(f[2], f[3], true, p.y) ||
        !degrees(f[4], f[5], false, p.x) || !valid(p)) {
      fix.valid = false;
      return true;
    }
    fix.point = p;
    fix.valid = true;
    fix.at = now;
    fix.satellites = uint8_t(std::atoi(f[7]));
    return true;
  }
};
}  // namespace maps
