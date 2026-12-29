#pragma once

#include <stddef.h>
#include <stdint.h>

namespace cellular {
constexpr size_t callAddressCapacity = 21;
constexpr size_t encodedCallSize = 43;

enum class CallDirection : uint8_t { unknown, incoming, outgoing };
enum class CallOutcome : uint8_t { unknown, completed, missed, failed, busy, noAnswer };

struct CallRecord {
  char address[callAddressCapacity]{};
  uint64_t unixStart = 0;
  uint64_t unixEnd = 0;
  uint32_t durationSeconds = 0;
  CallDirection direction = CallDirection::unknown;
  CallOutcome outcome = CallOutcome::unknown;
};

}
