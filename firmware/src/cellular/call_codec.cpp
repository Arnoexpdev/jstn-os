#include "call_codec.h"

#include <cstring>

namespace {
void put64(uint8_t* bytes, uint64_t value) {
  for (unsigned i = 0; i < 8; ++i) bytes[i] = static_cast<uint8_t>(value >> (8 * i));
}

uint64_t get64(const uint8_t* bytes) {
  uint64_t value = 0;
  for (unsigned i = 0; i < 8; ++i) value |= uint64_t(bytes[i]) << (8 * i);
  return value;
}

void put32(uint8_t* bytes, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) bytes[i] = static_cast<uint8_t>(value >> (8 * i));
}

uint32_t get32(const uint8_t* bytes) {
  return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
         (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
}
}

namespace cellular {
bool validCall(const CallRecord& record) {
  if (record.address[0] != '\0') {
    size_t addressLength = 0;
    while (addressLength < callAddressCapacity && record.address[addressLength] != '\0') {
      ++addressLength;
    }
    if (addressLength == callAddressCapacity) return false;
  }
  if (record.unixEnd != 0 && record.unixEnd < record.unixStart) return false;
  if (record.durationSeconds != 0 && record.unixEnd == 0) return false;
  return record.direction != CallDirection::unknown &&
         record.outcome != CallOutcome::unknown;
}

void encodeCall(uint8_t (&bytes)[encodedCallSize], CallRecord const& record) {
  std::memset(bytes, 0, sizeof(bytes));
  std::memcpy(bytes, record.address, callAddressCapacity);
  put64(bytes + 21, record.unixStart);
  put64(bytes + 29, record.unixEnd);
  put32(bytes + 37, record.durationSeconds);
  bytes[41] = static_cast<uint8_t>(record.direction);
  bytes[42] = static_cast<uint8_t>(record.outcome);
}

bool decodeCall(const uint8_t (&bytes)[encodedCallSize], CallRecord& record) {
  record = {};
  std::memcpy(record.address, bytes, callAddressCapacity);
  record.address[callAddressCapacity - 1] = '\0';
  record.unixStart = get64(bytes + 21);
  record.unixEnd = get64(bytes + 29);
  record.durationSeconds = get32(bytes + 37);
  record.direction = static_cast<CallDirection>(bytes[41]);
  record.outcome = static_cast<CallOutcome>(bytes[42]);
  return validCall(record);
}

}
