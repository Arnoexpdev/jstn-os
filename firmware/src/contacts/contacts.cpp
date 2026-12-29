#include "contacts.h"
#include "number_match.h"
#include "validation.h"

#include <cstring>

#include "../os/hal/blob_store.h"

namespace {
constexpr uint8_t kVersion = 1;
constexpr size_t kHeaderSize = 6;
constexpr size_t kEntrySize = 4 + contacts::nameCapacity + contacts::numberCapacity;
constexpr size_t kMaxBlobSize = kHeaderSize + contacts::maxEntries * kEntrySize;

uint32_t readId(const uint8_t* bytes) {
  return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
         (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
}

void writeId(uint8_t* bytes, uint32_t id) {
  for (unsigned i = 0; i < 4; ++i) {
    bytes[i] = static_cast<uint8_t>(id >> (8 * i));
  }
}

using contacts::detail::validName;
using contacts::detail::validNumber;

bool numberInUse(const contacts::Book& book, const char* number, uint32_t exceptId = 0) {
  for (size_t i = 0; i < book.count; ++i) {
    const auto& entry = book.entries[i];
    if (entry.id != exceptId &&
        contacts::matchNumber(number, entry.number) != contacts::NumberMatch::none) return true;
  }
  return false;
}

void fill(contacts::Contact& contact, uint32_t id, const char* name, const char* number) {
  contact = contacts::Contact{};
  contact.id = id;
  std::strcpy(contact.name, name);
  std::strcpy(contact.number, number);
}

bool save(const contacts::Book& book, const char* key) {
  uint8_t bytes[kMaxBlobSize]{};
  bytes[0] = kVersion;
  bytes[1] = static_cast<uint8_t>(book.count);
  writeId(bytes + 2, book.nextId);
  for (size_t i = 0; i < book.count; ++i) {
    uint8_t* entry = bytes + kHeaderSize + i * kEntrySize;
    writeId(entry, book.entries[i].id);
    std::memcpy(entry + 4, book.entries[i].name, contacts::nameCapacity);
    std::memcpy(entry + 4 + contacts::nameCapacity, book.entries[i].number, contacts::numberCapacity);
  }
  return storage::write(key, bytes, kHeaderSize + book.count * kEntrySize);
}

contacts::ChangeResult commit(contacts::Book& book, const contacts::Book& candidate, const char* key) {
  if (!save(candidate, key)) {
    return contacts::ChangeResult::writeFailed;
  }
  book = candidate;
  return contacts::ChangeResult::saved;
}
}

namespace contacts {

LoadResult load(Book& book, const char* key) {
  uint8_t bytes[kMaxBlobSize];
  size_t size = sizeof(bytes);
  const auto result = storage::read(key, bytes, size);
  if (result == storage::ReadResult::missing) {
    book = Book{};
    return LoadResult::empty;
  }
  if (result != storage::ReadResult::ok || size < kHeaderSize || bytes[0] != kVersion ||
      bytes[1] > maxEntries || size != kHeaderSize + bytes[1] * kEntrySize) {
    return LoadResult::error;
  }
  const uint32_t nextId = readId(bytes + 2);
  if (nextId == 0) {
    return LoadResult::error;
  }

  Book decoded;
  decoded.nextId = nextId;
  for (size_t i = 0; i < bytes[1]; ++i) {
    const uint8_t* entry = bytes + kHeaderSize + i * kEntrySize;
    Contact& contact = decoded.entries[i];
    contact.id = readId(entry);
    std::memcpy(contact.name, entry + 4, nameCapacity);
    std::memcpy(contact.number, entry + 4 + nameCapacity, numberCapacity);
    if (contact.id == 0 || contact.id >= nextId || find(decoded, contact.id) != nullptr ||
        !validFields(contact)) {
      return LoadResult::error;
    }
    ++decoded.count;
  }

  book = decoded;
  return book.count == 0 ? LoadResult::empty : LoadResult::ready;
}

const Contact* find(const Book& book, uint32_t id) {
  for (size_t i = 0; i < book.count; ++i) {
    if (book.entries[i].id == id) {
      return &book.entries[i];
    }
  }
  return nullptr;
}

ChangeResult insert(Book& book, const char* name, const char* number, const char* key) {
  if (!validName(name) || !validNumber(number)) {
    return ChangeResult::invalid;
  }
  if (numberInUse(book, number)) return ChangeResult::duplicate;
  if (book.count >= maxEntries || book.nextId == UINT32_MAX) {
    return ChangeResult::full;
  }
  Book candidate = book;
  fill(candidate.entries[candidate.count++], candidate.nextId++, name, number);
  return commit(book, candidate, key);
}

ChangeResult update(Book& book, uint32_t id, const char* name, const char* number, const char* key) {
  if (!validName(name) || !validNumber(number)) {
    return ChangeResult::invalid;
  }
  const Contact* previous = find(book, id);
  if (previous == nullptr) {
    return ChangeResult::missing;
  }
  if (numberInUse(book, number, id)) return ChangeResult::duplicate;
  Book candidate = book;
  fill(candidate.entries[previous - book.entries], id, name, number);
  return commit(book, candidate, key);
}

ChangeResult remove(Book& book, uint32_t id, const char* key) {
  const Contact* previous = find(book, id);
  if (previous == nullptr) {
    return ChangeResult::missing;
  }
  Book candidate = book;
  const size_t index = previous - book.entries;
  for (size_t i = index + 1; i < candidate.count; ++i) {
    candidate.entries[i - 1] = candidate.entries[i];
  }
  candidate.entries[--candidate.count] = Contact{};
  return commit(book, candidate, key);
}

}
