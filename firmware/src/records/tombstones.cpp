#include "tombstones.h"

#include <cstring>

#include "file.h"
#include "wire.h"

namespace records {
namespace {
// Wire layout: a 12-byte header (signature, count, checksum) followed by
// `count` 8-byte little-endian identities. The header checksum covers the
// first 8 bytes; reads also validate identities and exact file length.
constexpr size_t kHeaderSize = 12;
constexpr size_t kIdentitySize = 8;

inline void put64(uint8_t* bytes, uint64_t value) {
  for (unsigned i = 0; i < 8; ++i) bytes[i] = static_cast<uint8_t>(value >> (8 * i));
}

inline uint64_t get64(const uint8_t* bytes) {
  uint64_t value = 0;
  for (unsigned i = 0; i < 8; ++i) value |= uint64_t(bytes[i]) << (8 * i);
  return value;
}
}

Status Tombstones::readHeader(Header& header) const {
  detail::File file(files_);
  const auto status = file.open(committed());
  if (status != Status::ok) return status;
  uint8_t bytes[kHeaderSize];
  const auto read = file.read(bytes, sizeof(bytes));
  if (read != Status::ok) return read;
  if (detail::get32(bytes) != signature ||
      detail::get32(bytes + 8) != detail::checksum(bytes, 8)) {
    return Status::corrupt;
  }
  header.count = detail::get32(bytes + 4);
  if (header.count > limit) return Status::corrupt;
  return file.close(false);
}

Status Tombstones::readAll(uint64_t* identities, uint32_t& count) const {
  Header header;
  const auto status = readHeader(header);
  if (status != Status::ok) return status;
  count = header.count;

  detail::File file(files_);
  const auto opened = file.open(committed());
  if (opened != Status::ok) return opened;
  // Skip the header before reading the identities.
  uint8_t skip[kHeaderSize];
  const auto skipped = file.read(skip, sizeof(skip));
  if (skipped != Status::ok) return skipped;
  for (uint32_t i = 0; i < count; ++i) {
    uint8_t wire[kIdentitySize];
    const auto read = file.read(wire, sizeof(wire));
    if (read != Status::ok) return read;
    identities[i] = get64(wire);
    if (identities[i] == 0) return Status::corrupt;
    for (uint32_t j = 0; j < i; ++j) {
      if (identities[j] == identities[i]) return Status::corrupt;
    }
  }
  const auto end = file.end();
  if (end != Status::ok) return end;
  return file.close(false);
}

Status Tombstones::writeAll(const uint64_t* identities, uint32_t count) {
  if (count > limit) return Status::invalid;
  detail::File stage(files_);
  auto status = stage.open(staged(), true);
  if (status != Status::ok) return status;
  uint8_t header[kHeaderSize];
  detail::put32(header, signature);
  detail::put32(header + 4, count);
  detail::put32(header + 8, detail::checksum(header, 8));
  status = stage.write(header, sizeof(header));
  if (status != Status::ok) return status;
  for (uint32_t i = 0; i < count; ++i) {
    uint8_t wire[kIdentitySize];
    put64(wire, identities[i]);
    status = stage.write(wire, sizeof(wire));
    if (status != Status::ok) return status;
  }
  status = stage.close(true);
  if (status != Status::ok) return status;
  status = files_.publish(staged(), committed());
  if (status == Status::ok) stage.published();
  return status;
}

Status Tombstones::contains(uint64_t identity, bool& present) const {
  present = false;
  if (identity == 0) return Status::ok;
  uint64_t identities[limit];
  uint32_t count = 0;
  const auto status = readAll(identities, count);
  if (status != Status::ok && status != Status::missing) return status;
  if (status == Status::missing) return Status::ok;
  for (uint32_t i = 0; i < count; ++i) {
    if (identities[i] == identity) {
      present = true;
      return Status::ok;
    }
  }
  return Status::ok;
}

Status Tombstones::add(uint64_t identity) {
  if (identity == 0) return Status::ok;
  uint64_t identities[limit];
  uint32_t count = 0;
  auto status = readAll(identities, count);
  if (status != Status::ok && status != Status::missing) return status;
  if (status == Status::ok) {
    for (uint32_t i = 0; i < count; ++i) {
      if (identities[i] == identity) return Status::ok;
    }
  } else {
    count = 0;
  }
  if (count == limit) {
    // Evict the oldest identity to keep the set bounded.
    for (uint32_t i = 1; i < count; ++i) identities[i - 1] = identities[i];
    count--;
  }
  identities[count++] = identity;
  return writeAll(identities, count);
}

Status Tombstones::count(uint32_t& result) const {
  uint64_t identities[limit];
  uint32_t count = 0;
  const auto status = readAll(identities, count);
  if (status == Status::missing) {
    result = 0;
    return Status::ok;
  }
  if (status != Status::ok) return status;
  result = count;
  return Status::ok;
}
}