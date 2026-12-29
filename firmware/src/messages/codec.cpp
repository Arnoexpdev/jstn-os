#include "codec.h"
#include "codec_detail.h"

namespace messages {
using namespace detail;

bool validMessage(const Message& message) {
  return valid(message);
}

void encodeMessage(uint8_t (&bytes)[encodedMessageSize], const Message& message) {
  static_assert(encodedMessageSize == kEntrySize + kDeliverySize, "SMS payload size");
  std::memset(bytes, 0, sizeof(bytes));
  encode(bytes, message);
}

bool decodeMessage(const uint8_t (&bytes)[encodedMessageSize], Message& message) {
  decode(message, bytes, true);
  return valid(message);
}

}
