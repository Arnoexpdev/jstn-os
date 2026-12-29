#pragma once
#include "../../os/hal/touch.h"
#include <stddef.h>

namespace cst66xx {
constexpr size_t reportHeader = 4, contactBytes = 5, maxContacts = 5;
inline uint16_t littleEndian(const uint8_t* bytes) {
  return bytes[0] | (static_cast<uint16_t>(bytes[1]) << 8);
}
namespace detail {
// Callers first validate contact count and buffer extent.
inline uint16_t checksum(const uint8_t* report, unsigned contacts) {
  uint16_t result = 0x55;
  for (size_t i = 0; i < contacts * contactBytes; ++i) result += report[reportHeader + i];
  return result;
}
inline void contacts(const uint8_t* report, unsigned count, unsigned keys,
                     int width, int height, touch::Point& point, bool& active) {
  active = false;
  for (unsigned i = keys; i < count; ++i) {
    const uint8_t* contact = report + reportHeader + i * contactBytes;
    if ((contact[4] >> 4) == 0) continue;
    const int16_t x = contact[0] | ((contact[3] & 0x0f) << 8);
    const int16_t y = contact[1] | ((contact[3] & 0xf0) << 4);
    if (x < width && y < height) {
      point = {x, y}; active = true; break;
    }
  }
}
}
// Pure bounded decoder; failure preserves both outputs. Valid inactive reports
// preserve the point and clear active, matching the existing platform behavior.
inline bool decode(const uint8_t* report, size_t size, int width, int height,
                   touch::Point& point, bool& active) {
  if (!report || size < reportHeader) return false;
  const unsigned keys = report[3] >> 4;
  const unsigned count = (report[3] & 0x0f) + keys;
  if (count > maxContacts || size < reportHeader + count * contactBytes ||
      detail::checksum(report, count) != littleEndian(report) || report[2] != 0xff) return false;
  detail::contacts(report, count, keys, width, height, point, active);
  return true;
}
}
