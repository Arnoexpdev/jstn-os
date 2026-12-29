#pragma once

#include "types.h"

namespace messages {
// Version 2 message payload shared with the bounded record store.
constexpr size_t encodedMessageSize = 18 + addressCapacity + bodyCapacity;
bool validMessage(const Message& message);
void encodeMessage(uint8_t (&bytes)[encodedMessageSize], const Message& message);
bool decodeMessage(const uint8_t (&bytes)[encodedMessageSize], Message& message);

}
