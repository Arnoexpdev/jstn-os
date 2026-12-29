#pragma once

#include "types.h"
#include <cstring>

namespace messages {
namespace detail {
constexpr size_t kAddressOffset = 10;
constexpr size_t kBodyOffset = kAddressOffset + addressCapacity;
constexpr size_t kEntrySize = kBodyOffset + bodyCapacity;
constexpr size_t kDeliverySize = 8;

inline bool validAddress(const char* address) {
  bool nonSpace = false;
  for (size_t i = 0; i < addressCapacity; ++i) {
    const char byte = address[i];
    if (byte == '\0') {
      return nonSpace;
    }
    if (byte < ' ' || byte > '~') {
      return false;
    }
    nonSpace = nonSpace || byte != ' ';
  }
  return false;
}

inline bool validBody(const char* body) {
  const auto* bytes = reinterpret_cast<const uint8_t*>(body);
  for (size_t index = 0; index < bodyCapacity;) {
    const uint8_t first = bytes[index++];
    if (first == 0) {
      return index > 1;
    }
    if (first < 0x80) {
      continue;
    }
    if (first < 0xc2 || first > 0xf4) {
      return false;
    }
    const size_t trail = first <= 0xdf ? 1 : (first <= 0xef ? 2 : 3);
    if (index + trail >= bodyCapacity) {
      return false;
    }
    uint32_t codePoint = first & (0x7f >> (trail + 1));
    for (size_t i = 0; i < trail; ++i) {
      const uint8_t next = bytes[index++];
      if ((next & 0xc0) != 0x80) {
        return false;
      }
      codePoint = (codePoint << 6) | (next & 0x3f);
    }
    constexpr uint32_t kMinimum[] = {0, 0x80, 0x800, 0x10000};
    if (codePoint < kMinimum[trail] || codePoint > 0x10ffff ||
        (codePoint >= 0xd800 && codePoint <= 0xdfff)) {
      return false;
    }
  }
  return false;
}

inline bool validStatus(Direction direction, Status status) {
  if (direction == Direction::incoming) {
    return status == Status::received;
  }
  return direction == Direction::outgoing &&
         (status == Status::queued || status == Status::sent ||
          status == Status::failed || status == Status::uncertain);
}

inline bool valid(const Message& message) {
  return validStatus(message.direction, message.status) &&
         validAddress(message.address) && validBody(message.body);
}

inline void encode(uint8_t* bytes, const Message& message) {
  bytes[0] = static_cast<uint8_t>(message.direction);
  bytes[1] = static_cast<uint8_t>(message.status);
  for (unsigned i = 0; i < 8; ++i) {
    bytes[2 + i] = static_cast<uint8_t>(message.unixSeconds >> (8 * i));
    bytes[kEntrySize + i] = static_cast<uint8_t>(message.deliveryId >> (8 * i));
  }
  std::strcpy(reinterpret_cast<char*>(bytes + kAddressOffset), message.address);
  std::strcpy(reinterpret_cast<char*>(bytes + kBodyOffset), message.body);
}

inline void decode(Message& message, const uint8_t* bytes, bool hasDelivery) {
  message.unread = false;
  message.direction = static_cast<Direction>(bytes[0]);
  message.status = static_cast<Status>(bytes[1]);
  message.unixSeconds = 0;
  message.deliveryId = 0;
  for (unsigned i = 0; i < 8; ++i) {
    message.unixSeconds |= uint64_t(bytes[2 + i]) << (8 * i);
    if (hasDelivery) message.deliveryId |= uint64_t(bytes[kEntrySize + i]) << (8 * i);
  }
  std::memcpy(message.address, bytes + kAddressOffset, addressCapacity);
  std::memcpy(message.body, bytes + kBodyOffset, bodyCapacity);
}

}
}
