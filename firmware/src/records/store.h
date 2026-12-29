#pragma once

#include <cstring>

#include "codecs.h"
#include "files.h"
#include "file.h"
#include "wire.h"

namespace records {

// Single-owner collections. Cursors are exclusive record IDs, so deleting
// an item does not shift a caller's cursor. Appends always receive a new ID.
template <class Codec>
class Store {
 public:
  using Value = typename Codec::Value;
  static constexpr uint32_t limit = Codec::limit;
  static constexpr size_t wireRecordSize = 8 + Codec::payloadSize;

  explicit Store(Files& files) : files_(files) {}

  Status add(const Value& value, uint32_t& id) {
    if (!Codec::valid(value)) return Status::invalid;
    return change(Operation::add, 0, &value, &id);
  }

  Status update(uint32_t id, const Value& value) {
    if (id == 0 || !Codec::valid(value)) return Status::invalid;
    return change(Operation::update, id, &value, nullptr);
  }

  Status remove(uint32_t id) {
    if (id == 0) return Status::invalid;
    return change(Operation::remove, id, nullptr, nullptr);
  }

  Status page(uint32_t after, size_t size, Page<Value>& result) {
    result.count = 0;
    result.next = after;
    result.more = false;
    if (size == 0 || size > maxPageSize) return Status::invalid;
    detail::File file(files_);
    Header header;
    const auto opened = start(file, header);
    if (opened == Status::missing) return Status::ok;
    if (opened != Status::ok) return opened;

    uint32_t previous = 0;
    for (uint32_t i = 0; i < header.count; ++i) {
      Entry<Value> entry;
      const auto status = readEntry(file, header, previous, entry);
      if (status != Status::ok) return failedPage(result, after, status);
      previous = entry.id;
      if (entry.id <= after) continue;
      if (result.count == size) {
        result.more = true;
        continue;
      }
      result.entries[result.count++] = entry;
      result.next = entry.id;
    }
    const auto end = file.end();
    const auto status = end == Status::ok ? file.close(false) : end;
    return status == Status::ok ? status : failedPage(result, after, status);
  }

  template <class Visitor>
  Status visit(const Visitor& visitor, uint32_t* count = nullptr) {
    if (count) *count = 0;
    detail::File file(files_);
    Header header;
    const auto opened = start(file, header);
    if (opened != Status::ok) return opened;
    if (count) *count = header.count;
    uint32_t previous = 0;
    for (uint32_t i = 0; i < header.count; ++i) {
      Entry<Value> entry;
      const auto status = readEntry(file, header, previous, entry);
      if (status != Status::ok) return status;
      previous = entry.id;
      visitor(entry);
    }
    const auto end = file.end();
    return end == Status::ok ? file.close(false) : end;
  }

  Status verify() { return visit([](const Entry<Value>&) {}); }

  // Migration can seed exact IDs in an uninitialized collection. If a
  // previous attempt published the same records, verification is enough.
  template <class Source>
  Status seed(uint32_t count, uint32_t nextId, const Source& entryAt) {
    if (count > limit || nextId <= count) return Status::invalid;
    auto status = verifySeed(count, nextId, entryAt);
    if (status != Status::missing) return status;

    detail::File stage(files_);
    status = stage.open(Codec::staged(), true);
    if (status != Status::ok) return status;
    Header header;
    header.count = count;
    header.nextId = nextId;
    status = writeHeader(stage, header);
    if (status != Status::ok) return status;
    uint32_t previous = 0;
    for (uint32_t i = 0; i < count; ++i) {
      const auto entry = entryAt(i);
      if (entry.id <= previous || entry.id >= nextId || !Codec::valid(entry.value)) {
        return Status::invalid;
      }
      status = writeEntry(stage, entry.id, entry.value);
      if (status != Status::ok) return status;
      previous = entry.id;
    }
    status = stage.close(true);
    if (status != Status::ok) return status;
    status = files_.publish(Codec::staged(), Codec::committed());
    if (status != Status::ok) return status;
    stage.published();
    return verifySeed(count, nextId, entryAt);
  }

 private:
  enum class Operation { add, update, remove };
  struct Header {
    uint32_t count = 0;
    uint32_t nextId = 1;
  };

  static Status failedPage(Page<Value>& result, uint32_t after, Status status) {
    result.count = 0;
    result.next = after;
    result.more = false;
    return status;
  }

  static Status start(detail::File& file, Header& header) {
    auto status = file.open(Codec::committed());
    if (status != Status::ok) return status;
    uint8_t bytes[16];
    status = file.read(bytes, sizeof(bytes));
    if (status != Status::ok) return status;
    if (detail::get32(bytes) != Codec::signature ||
        detail::get32(bytes + 12) != detail::checksum(bytes, 12)) return Status::corrupt;
    header.count = detail::get32(bytes + 4);
    header.nextId = detail::get32(bytes + 8);
    return header.count <= limit && header.nextId > header.count ? Status::ok : Status::corrupt;
  }

  static Status writeHeader(detail::File& file, const Header& header) {
    uint8_t bytes[16];
    detail::put32(bytes, Codec::signature);
    detail::put32(bytes + 4, header.count);
    detail::put32(bytes + 8, header.nextId);
    detail::put32(bytes + 12, detail::checksum(bytes, 12));
    return file.write(bytes, sizeof(bytes));
  }

  static Status readEntry(detail::File& file, const Header& header, uint32_t previous,
                          Entry<Value>& entry) {
    uint8_t wire[wireRecordSize];
    const auto status = file.read(wire, sizeof(wire));
    if (status != Status::ok) return status;
    entry.id = detail::get32(wire);
    if (entry.id <= previous || entry.id >= header.nextId ||
        detail::get32(wire + 4 + Codec::payloadSize) !=
            detail::checksum(wire, 4 + Codec::payloadSize)) return Status::corrupt;
    uint8_t payload[Codec::payloadSize];
    std::memcpy(payload, wire + 4, sizeof(payload));
    return Codec::decode(payload, entry) ? Status::ok : Status::corrupt;
  }

  static Status writeEntry(detail::File& file, uint32_t id, const Value& value) {
    uint8_t payload[Codec::payloadSize]{};
    Codec::encode(payload, value);
    uint8_t wire[wireRecordSize];
    detail::put32(wire, id);
    std::memcpy(wire + 4, payload, sizeof(payload));
    detail::put32(wire + 4 + sizeof(payload), detail::checksum(wire, 4 + sizeof(payload)));
    return file.write(wire, sizeof(wire));
  }

  template <class Source>
  Status verifySeed(uint32_t count, uint32_t nextId, const Source& entryAt) {
    detail::File file(files_);
    Header header;
    const auto opened = start(file, header);
    if (opened != Status::ok) return opened;
    if (header.count != count || header.nextId != nextId) return Status::conflict;
    uint32_t previous = 0;
    for (uint32_t i = 0; i < count; ++i) {
      Entry<Value> actual;
      const auto status = readEntry(file, header, previous, actual);
      if (status != Status::ok) return status;
      previous = actual.id;
      const auto expected = entryAt(i);
      if (actual.id != expected.id || !Codec::valid(expected.value)) return Status::conflict;
      uint8_t actualBytes[Codec::payloadSize]{};
      uint8_t expectedBytes[Codec::payloadSize]{};
      Codec::encode(actualBytes, actual.value);
      Codec::encode(expectedBytes, expected.value);
      if (std::memcmp(actualBytes, expectedBytes, sizeof(actualBytes)) != 0) return Status::conflict;
    }
    const auto end = file.end();
    return end == Status::ok ? file.close(false) : end;
  }

  Status change(Operation operation, uint32_t target, const Value* value, uint32_t* newId) {
    detail::File source(files_);
    Header header;
    const auto opened = start(source, header);
    if (opened != Status::ok && opened != Status::missing) return opened;
    if (operation != Operation::add && (header.count == 0 || target >= header.nextId)) {
      return Status::missing;
    }
    if (operation == Operation::add && (header.count == limit || header.nextId == UINT32_MAX)) {
      return Status::full;
    }

    Header candidate = header;
    if (operation == Operation::add) {
      target = candidate.nextId++;
      ++candidate.count;
    } else if (operation == Operation::remove) {
      --candidate.count;
    }

    detail::File stage(files_);
    auto status = stage.open(Codec::staged(), true);
    if (status != Status::ok) return status;
    status = writeHeader(stage, candidate);
    if (status != Status::ok) return status;
    bool found = false;
    uint32_t previous = 0;
    for (uint32_t i = 0; i < header.count; ++i) {
      Entry<Value> entry;
      status = readEntry(source, header, previous, entry);
      if (status != Status::ok) return status;
      previous = entry.id;
      if (entry.id == target) {
        found = true;
        if (operation == Operation::remove) continue;
      }
      const auto& output = entry.id == target ? *value : entry.value;
      status = writeEntry(stage, entry.id, output);
      if (status != Status::ok) return status;
    }
    if (opened == Status::ok) {
      status = source.end();
      if (status != Status::ok) return status;
      status = source.close(false);
      if (status != Status::ok) return status;
    }
    if (operation == Operation::add) {
      status = writeEntry(stage, target, *value);
      if (status != Status::ok) return status;
    } else if (!found) {
      return Status::missing;
    }
    status = stage.close(true);
    if (status != Status::ok) return status;
    status = files_.publish(Codec::staged(), Codec::committed());
    if (status == Status::ok) {
      stage.published();
      if (newId) *newId = target;
    }
    return status;
  }

  Files& files_;
};

using ContactStore = Store<detail::Contacts>;
using MessageStore = Store<detail::Messages>;
using CallStore = Store<detail::Calls>;
}
