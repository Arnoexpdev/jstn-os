#pragma once

#include "types.h"

namespace messages {
constexpr size_t maxSeptets = 160;
constexpr size_t maxPduBytes = 176;

struct SubmitPdu {
  char hex[2 * maxPduBytes + 1]{};
  size_t tpduLength = 0;
};

bool validRecipient(const char* address);
int septetCount(const char* text);
bool encodeSubmit(const char* address, const char* text, SubmitPdu& pdu);
bool decodeDelivery(const char* hex, size_t tpduLength, Message& message);
}
