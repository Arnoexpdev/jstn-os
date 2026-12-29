#pragma once

#include "../records/files.h"

namespace archive {
constexpr size_t maxPayload = 368;
constexpr uint32_t maxBatch = 256;
constexpr size_t maxPage = 4;

struct Batch {
  uint32_t id = 0;
  uint32_t media = 0;
  uint32_t count = 0;
};

struct Item {
  uint32_t id = 0;
  size_t size = 0;
  uint8_t bytes[maxPayload];
};

struct Page {
  Item items[maxPage];
  size_t count = 0;
  uint32_t next = 0;
  bool more = false;
};

enum class State : uint8_t { prepared = 1, committed, reclaimed };

using records::Status;

// A batch ID refers to the same immutable selection on each retry.
// A production source must atomically remove the exact batch and persist
// the retirement receipt together. The archive engine operates under
// the same owner so no source mutation can race verification and reclaim.
class Source {
 public:
  virtual ~Source() = default;
  virtual Status item(const Batch& batch, uint32_t index, Item& output) = 0;
  virtual Status retired(const Batch& batch, bool& result) = 0;
  virtual Status retire(const Batch& batch) = 0;
};

class Archive {
 public:
  Archive(records::Files& internal, records::Files& card, Source& source)
      : internal_(internal), card_(card), source_(source) {}

  // mountedMedia is the identity verified by the caller when it mounted
  // this card. A session must be cancelled before changing mounted media.
  Status copy(const Batch& batch, uint32_t mountedMedia);
  Status reclaim(const Batch& batch, uint32_t mountedMedia);
  Status page(const Batch& batch, uint32_t mountedMedia, uint32_t after, Page& output);
  Status pending(Batch& batch, State& state);

 private:
  Status save(const Batch& batch, State state);
  Status verify(const Batch& batch, bool compareSource);
  records::Files& internal_;
  records::Files& card_;
  Source& source_;
};
}
