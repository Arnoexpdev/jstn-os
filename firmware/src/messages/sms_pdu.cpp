#include "sms_pdu.h"

#include <cstring>

namespace {
constexpr uint16_t kAlphabet[128] = {
    '@', 0xa3, '$', 0xa5, 0xe8, 0xe9, 0xf9, 0xec, 0xf2, 0xc7, '\n', 0xd8, 0xf8, '\r', 0xc5, 0xe5,
    0x394, '_', 0x3a6, 0x393, 0x39b, 0x3a9, 0x3a0, 0x3a8, 0x3a3, 0x398, 0x39e, 0, 0xc6, 0xe6, 0xdf, 0xc9,
    ' ', '!', '"', '#', 0xa4, '%', '&', '\'', '(', ')', '*', '+', ',', '-', '.', '/',
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':', ';', '<', '=', '>', '?',
    0xa1, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O',
    'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', 0xc4, 0xd6, 0xd1, 0xdc, 0xa7,
    0xbf, 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',
    'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z', 0xe4, 0xf6, 0xf1, 0xfc, 0xe0};
struct Extension { uint8_t code; uint16_t value; };
constexpr Extension kExtensions[] = {
    {0x0a, '\f'}, {0x14, '^'}, {0x28, '{'}, {0x29, '}'}, {0x2f, '\\'}, {0x3c, '['},
    {0x3d, '~'}, {0x3e, ']'}, {0x40, '|'}, {0x65, 0x20ac}};
constexpr uint8_t kEscape = 0x1b;

int packText(const char* text, uint8_t* septets) {
  if (text == nullptr) {
    return -1;
  }
  size_t used = 0;
  bool hasText = false;
  for (; *text; ++text) {
    const char byte = *text;
    if (byte < ' ' || byte > '~' || used == messages::maxSeptets) {
      return -1;
    }
    hasText = hasText || byte != ' ';
    for (uint8_t i = 0; i < 128; ++i) {
      if (kAlphabet[i] == byte) {
        septets[used++] = i;
        break;
      }
      if (i == 127) {
        bool found = false;
        for (const auto& entry : kExtensions) {
          if (entry.value == byte && used + 2 <= messages::maxSeptets) {
            septets[used++] = kEscape;
            septets[used++] = entry.code;
            found = true;
            break;
          }
        }
        if (!found) {
          return -1;
        }
      }
    }
  }
  return hasText ? static_cast<int>(used) : -1;
}

int hexValue(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  return -1;
}

int bcd(uint8_t byte) {
  const int tens = byte & 15;
  const int ones = byte >> 4;
  return tens < 10 && ones < 10 ? tens * 10 + ones : -1;
}

uint64_t timestamp(const uint8_t* stamp) {
  const int year = bcd(stamp[0]) + 2000;
  const int month = bcd(stamp[1]);
  const int day = bcd(stamp[2]);
  const int hour = bcd(stamp[3]);
  const int minute = bcd(stamp[4]);
  const int second = bcd(stamp[5]);
  const int tz = bcd(stamp[6] & 0xf7);
  if (year < 2000 || month < 1 || month > 12 || day < 1 ||
      hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59 ||
      tz < 0 || tz > 56) {
    return 0;
  }
  const auto leap = [](int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); };
  const int monthDays[] = {31, leap(year) ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (day > monthDays[month - 1]) {
    return 0;
  }
  int days = day - 1;
  for (int y = 1970; y < year; ++y) days += leap(y) ? 366 : 365;
  for (int i = 0; i < month - 1; ++i) days += monthDays[i];
  const int offset = stamp[6] & 8 ? -tz : tz;
  return int64_t(days) * 86400 + hour * 3600 + minute * 60 + second - offset * 900;
}

uint8_t septet(const uint8_t* data, size_t count, size_t index) {
  const size_t bit = index * 7;
  uint16_t window = data[bit / 8];
  if (bit / 8 + 1 < count) window |= uint16_t(data[bit / 8 + 1]) << 8;
  return (window >> (bit % 8)) & 0x7f;
}

bool appendUtf8(char* text, size_t capacity, size_t& used, uint16_t value) {
  if (value == 0 || (value >= 0xd800 && value <= 0xdfff)) return false;
  const size_t bytes = value < 0x80 ? 1 : (value < 0x800 ? 2 : 3);
  if (used + bytes >= capacity) return false;
  if (bytes == 3) text[used++] = 0xe0 | (value >> 12);
  if (bytes == 2) text[used++] = 0xc0 | (value >> 6);
  if (bytes == 3) text[used++] = 0x80 | ((value >> 6) & 0x3f);
  text[used++] = bytes == 1 ? value : 0x80 | (value & 0x3f);
  return true;
}

bool readAlphabet(const uint8_t* data, size_t length, size_t count,
                  char* text, size_t capacity, bool asciiOnly) {
  size_t used = 0;
  for (size_t i = 0; i < count; ++i) {
    const uint8_t code = septet(data, length, i);
    uint16_t value = kAlphabet[code];
    if (code == kEscape && i + 1 < count) {
      const uint8_t extension = septet(data, length, ++i);
      for (const auto& entry : kExtensions) {
        if (entry.code == extension) value = entry.value;
      }
    }
    if ((asciiOnly && (value < ' ' || value > '~')) ||
        !appendUtf8(text, capacity, used, value)) return false;
  }
  return used != 0;
}
}

namespace messages {
bool validRecipient(const char* address) {
  if (address == nullptr) return false;
  if (*address == '+') ++address;
  size_t count = 0;
  while (count < 16 && address[count] >= '0' && address[count] <= '9') ++count;
  return count >= 3 && count <= 15 && address[count] == '\0';
}

int septetCount(const char* text) {
  uint8_t septets[maxSeptets];
  return packText(text, septets);
}

bool encodeSubmit(const char* address, const char* text, SubmitPdu& pdu) {
  uint8_t septets[maxSeptets];
  const int count = packText(text, septets);
  if (!validRecipient(address) || count < 0) return false;
  const bool international = *address == '+';
  const char* digits = address + international;
  const size_t digitsCount = std::strlen(digits);
  uint8_t bytes[maxPduBytes]{0, 1, 0, static_cast<uint8_t>(digitsCount),
                             static_cast<uint8_t>(international ? 0x91 : 0x81)};
  size_t length = 5;
  for (size_t i = 0; i < digitsCount; i += 2) {
    const uint8_t high = i + 1 == digitsCount ? 15 : digits[i + 1] - '0';
    bytes[length++] = (high << 4) | (digits[i] - '0');
  }
  bytes[length++] = 0;  // TP-PID
  bytes[length++] = 0;  // GSM default alphabet
  bytes[length++] = static_cast<uint8_t>(count);
  for (int i = 0; i < count; ++i) {
    const unsigned bit = i * 7;
    bytes[length + bit / 8] |= septets[i] << (bit % 8);
    if (bit % 8 > 1) bytes[length + bit / 8 + 1] |= septets[i] >> (8 - bit % 8);
  }
  length += (count * 7 + 7) / 8;
  constexpr char kHex[] = "0123456789ABCDEF";
  for (size_t i = 0; i < length; ++i) {
    pdu.hex[2 * i] = kHex[bytes[i] >> 4];
    pdu.hex[2 * i + 1] = kHex[bytes[i] & 15];
  }
  pdu.hex[2 * length] = '\0';
  pdu.tpduLength = length - 1;
  return true;
}

bool decodeDelivery(const char* hex, size_t tpduLength, Message& message) {
  const size_t length = std::strlen(hex);
  if (length < 24 || length % 2 != 0 || length > 2 * maxPduBytes) return false;
  uint8_t bytes[maxPduBytes];
  for (size_t i = 0; i < length / 2; ++i) {
    const int high = hexValue(hex[2 * i]);
    const int low = hexValue(hex[2 * i + 1]);
    if (high < 0 || low < 0) return false;
    bytes[i] = (high << 4) | low;
  }
  const size_t start = 1 + bytes[0];
  if (tpduLength < 13 || start + tpduLength != length / 2) return false;
  const uint8_t* tpdu = bytes + start;
  // Accept a single SMS-DELIVER without a user-data header.
  if ((tpdu[0] & 0x43) != 0) return false;
  const size_t addressLength = tpdu[1];
  const size_t addressBytes = (addressLength + 1) / 2;
  if (addressLength == 0 || addressLength > 20 || 13 + addressBytes > tpduLength) return false;
  const uint8_t type = tpdu[2] & 0x70;
  const auto* address = tpdu + 3;
  Message decoded;
  if (type == 0x50) {
    if (!readAlphabet(address, addressBytes, addressLength * 4 / 7,
                      decoded.address, sizeof(decoded.address), true)) return false;
  } else {
    const size_t offset = type == 0x10;
    if (addressLength + offset >= sizeof(decoded.address)) return false;
    if (offset) decoded.address[0] = '+';
    for (size_t i = 0; i < addressLength; ++i) {
      const uint8_t digit = (address[i / 2] >> (4 * (i % 2))) & 15;
      if (digit > 9) return false;
      decoded.address[i + offset] = '0' + digit;
    }
  }
  const auto* fields = address + addressBytes;
  const uint8_t coding = fields[1];
  decoded.unixSeconds = timestamp(fields + 2);
  const size_t units = fields[9];
  const uint8_t* data = fields + 10;
  const size_t dataBytes = tpdu + tpduLength - data;
  if (units == 0 || dataBytes > 140) return false;
  if (coding == 0 && dataBytes == (units * 7 + 7) / 8) {
    if (!readAlphabet(data, dataBytes, units, decoded.body, sizeof(decoded.body), false)) return false;
  } else if (coding == 8 && units == dataBytes && units % 2 == 0) {
    size_t used = 0;
    for (size_t i = 0; i < units; i += 2) {
      const uint16_t value = (uint16_t(data[i]) << 8) | data[i + 1];
      if (!appendUtf8(decoded.body, sizeof(decoded.body), used, value)) return false;
    }
  } else {
    return false;
  }

  // Persist an identity for re-reading the same TPDU after a reset or failed deletion.
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < tpduLength; ++i) {
    hash ^= tpdu[i];
    hash *= 1099511628211ULL;
  }
  decoded.deliveryId = hash == 0 ? 1 : hash;
  message = decoded;
  return true;
}
}
