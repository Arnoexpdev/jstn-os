#include "history.h"
#include "codec_detail.h"

#include <cstring>
#include <memory>
#include <new>

#include "../os/hal/blob_store.h"

namespace {
using namespace messages;
using namespace messages::detail;
constexpr uint8_t kVersion = 2;
constexpr size_t kHeaderSize = 2;
constexpr size_t kMaxBlobSize = kHeaderSize + maxEntries * (kEntrySize + kDeliverySize);

bool store(const History& history, size_t index, const Message& message, const char* key) {
  const size_t count = history.count + (index == history.count);
  const size_t entrySize = kEntrySize + kDeliverySize;
  const size_t size = kHeaderSize + count * entrySize;
  std::unique_ptr<uint8_t[]> bytes(new (std::nothrow) uint8_t[size]{});
  if (!bytes) {
    return false;
  }
  bytes[0] = kVersion;
  bytes[1] = static_cast<uint8_t>(count);
  for (size_t i = 0; i < count; ++i) {
    const auto& record = i == index ? message : history.entries[i];
    if (!valid(record)) {
      return false;
    }
    encode(bytes.get() + kHeaderSize + i * entrySize, record);
  }
  return storage::write(key, bytes.get(), size);
}
}

namespace messages {

LoadResult load(History& history, const char* key) {
  std::unique_ptr<uint8_t[]> bytes(new (std::nothrow) uint8_t[kMaxBlobSize]);
  if (!bytes) {
    return LoadResult::error;
  }
  size_t size = kMaxBlobSize;
  const auto result = storage::read(key, bytes.get(), size);
  if (result == storage::ReadResult::missing) {
    history.count = 0;
    return LoadResult::empty;
  }
  if (result != storage::ReadResult::ok || size < kHeaderSize ||
      (bytes[0] != 1 && bytes[0] != kVersion) || bytes[1] > maxEntries) {
    return LoadResult::error;
  }
  const bool hasDelivery = bytes[0] == kVersion;
  const size_t entrySize = kEntrySize + (hasDelivery ? kDeliverySize : 0);
  if (size != kHeaderSize + bytes[1] * entrySize) {
    return LoadResult::error;
  }

  const size_t count = bytes[1];
  Message entry;
  for (size_t i = 0; i < count; ++i) {
    decode(entry, bytes.get() + kHeaderSize + i * entrySize, hasDelivery);
    if (!valid(entry)) {
      return LoadResult::error;
    }
  }
  for (size_t i = 0; i < count; ++i) {
    decode(history.entries[i], bytes.get() + kHeaderSize + i * entrySize, hasDelivery);
  }
  history.count = count;
  return count == 0 ? LoadResult::empty : LoadResult::ready;
}

ChangeResult append(History& history, const Message& message, const char* key) {
  if (!valid(message)) {
    return ChangeResult::invalid;
  }
  if (history.count >= maxEntries) {
    return ChangeResult::full;
  }
  if (!store(history, history.count, message, key)) {
    return ChangeResult::writeFailed;
  }
  history.entries[history.count++] = message;
  return ChangeResult::saved;
}

ChangeResult setOutgoingStatus(History& history, size_t index, Status status, const char* key) {
  if (history.count > maxEntries || index >= history.count) {
    return ChangeResult::missing;
  }
  Message updated = history.entries[index];
  if (updated.direction != Direction::outgoing || !validStatus(updated.direction, status)) {
    return ChangeResult::invalid;
  }
  updated.status = status;
  if (!store(history, index, updated, key)) {
    return ChangeResult::writeFailed;
  }
  history.entries[index].status = status;
  return ChangeResult::saved;
}
}
