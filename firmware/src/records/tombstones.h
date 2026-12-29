#pragma once

#include <stdint.h>

#include "files.h"

namespace records {
// A bounded, persistent record of deleted incoming SMS identities. A
// re-indication of an identity listed here is not recreated as an unread
// message. The owner approved this retention behaviour for 002-23.
//
// Identity is the same 64-bit value the PDU decoder persists as
// deliveryId. Zero means unknown and is never tombstoned. The set is
// insertion-ordered and bounded; when full the oldest identity is
// evicted so a long-lived deletion history cannot grow without limit.
//
// The file is committed with the same staged-write then atomic-rename
// pattern as the record store, so an interrupted update leaves the
// previous committed set intact. It never reads or writes NVS.
class Tombstones {
 public:
  static constexpr uint32_t limit = 64;
  static constexpr uint32_t signature = 0x01544d42;  // TMB, format 1

  explicit Tombstones(Files& files) : files_(files) {}

  // True when this identity was deleted and must not be recreated. A
  // storage or format error is reported so the caller can decide whether
  // to accept the message; it is never silently treated as "not found".
  Status contains(uint64_t identity, bool& present) const;

  // Record a deleted identity. Duplicates and the unknown zero identity
  // are ignored. Evicts the oldest entry when the set is full.
  Status add(uint64_t identity);

  // Number of identities currently retained. A missing file counts as 0.
  Status count(uint32_t& result) const;

  static const char* committed() { return "tombstones.rec"; }
  static const char* staged() { return "tombstones.tmp"; }

 private:
  struct Header {
    uint32_t count = 0;
  };

  Status readHeader(Header& header) const;
  Status readAll(uint64_t* identities, uint32_t& count) const;
  Status writeAll(const uint64_t* identities, uint32_t count);

  Files& files_;
};
}