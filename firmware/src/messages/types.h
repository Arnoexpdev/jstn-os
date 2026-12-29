#pragma once

#include <stddef.h>
#include <stdint.h>

namespace messages {
constexpr size_t maxEntries = 12;
constexpr size_t addressCapacity = 21;
constexpr size_t bodyCapacity = 321;

enum class Direction : uint8_t { incoming, outgoing };
enum class Status : uint8_t { received, queued, sent, failed, uncertain };

struct Message {
  char address[addressCapacity]{};
  char body[bodyCapacity]{};
  uint64_t unixSeconds = 0;  // Zero means the timestamp is unavailable.
  uint64_t deliveryId = 0;  // Persisted identity of an incoming modem record.
  Direction direction = Direction::incoming;
  Status status = Status::received;
  bool unread = false;  // Persisted by the bounded store only.
};

struct History {
  size_t count = 0;
  Message entries[maxEntries]{};  // Oldest stored message first.
};

enum class LoadResult { ready, empty, error };
enum class ChangeResult { saved, invalid, full, missing, writeFailed };

}
