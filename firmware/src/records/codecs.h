#pragma once

#include <cstring>
#include "types.h"
#include "../contacts/codec.h"
#include "../messages/codec.h"
#include "../cellular/call_codec.h"

namespace records {
namespace detail {
struct Contacts {
  using Value = contacts::Contact;
  static constexpr uint32_t limit = 128;
  static constexpr uint32_t signature = 0x01435241;  // ARC, format 1
  static constexpr size_t payloadSize = contacts::nameCapacity + contacts::numberCapacity;

  static const char* committed() { return "contacts.rec"; }
  static const char* staged() { return "contacts.tmp"; }
  static bool valid(const Value& value) { return contacts::validFields(value); }

  static void encode(uint8_t (&bytes)[payloadSize], const Value& value) {
    std::strcpy(reinterpret_cast<char*>(bytes), value.name);
    std::strcpy(reinterpret_cast<char*>(bytes + contacts::nameCapacity), value.number);
  }

  static bool decode(const uint8_t (&bytes)[payloadSize], Entry<Value>& entry) {
    entry.value.id = entry.id;
    std::memcpy(entry.value.name, bytes, sizeof(entry.value.name));
    std::memcpy(entry.value.number, bytes + contacts::nameCapacity, sizeof(entry.value.number));
    return valid(entry.value);
  }
};

struct Messages {
  using Value = messages::Message;
  static constexpr uint32_t limit = 256;
  static constexpr uint32_t signature = 0x014d5241;  // ARM, format 1
  static constexpr size_t payloadSize = messages::encodedMessageSize;

  static const char* committed() { return "messages.rec"; }
  static const char* staged() { return "messages.tmp"; }
  static bool valid(const Value& value) {
    return messages::validMessage(value) &&
           (!value.unread || value.direction == messages::Direction::incoming);
  }

  static void encode(uint8_t (&bytes)[payloadSize], const Value& value) {
    messages::encodeMessage(bytes, value);
    if (value.unread) bytes[0] |= 0x80;
  }

  static bool decode(const uint8_t (&bytes)[payloadSize], Entry<Value>& entry) {
    uint8_t payload[payloadSize];
    std::memcpy(payload, bytes, sizeof(payload));
    payload[0] &= 0x7f;
    if (!messages::decodeMessage(payload, entry.value)) return false;
    entry.value.unread = (bytes[0] & 0x80) != 0;
    return valid(entry.value);
  }
};

struct Calls {
  using Value = cellular::CallRecord;
  static constexpr uint32_t limit = 128;
  static constexpr uint32_t signature = 0x014c4143;  // CAL, format 1
  static constexpr size_t payloadSize = cellular::encodedCallSize;

  static const char* committed() { return "calls.rec"; }
  static const char* staged() { return "calls.tmp"; }
  static bool valid(const Value& value) { return cellular::validCall(value); }
  static void encode(uint8_t (&bytes)[payloadSize], const Value& value) {
    cellular::encodeCall(bytes, value);
  }
  static bool decode(const uint8_t (&bytes)[payloadSize], Entry<Value>& entry) {
    return cellular::decodeCall(bytes, entry.value);
  }
};
}
}
