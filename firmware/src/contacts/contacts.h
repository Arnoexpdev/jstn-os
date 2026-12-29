#pragma once

#include "codec.h"

namespace contacts {
constexpr char storageKey[] = "contacts_v1";

struct Book {
  uint32_t nextId = 1;
  size_t count = 0;
  Contact entries[maxEntries]{};
};

enum class LoadResult { ready, empty, error };
enum class ChangeResult { saved, invalid, full, missing, writeFailed, duplicate };

LoadResult load(Book& book, const char* key = storageKey);
const Contact* find(const Book& book, uint32_t id);
ChangeResult insert(Book& book, const char* name, const char* number, const char* key = storageKey);
ChangeResult update(Book& book, uint32_t id, const char* name, const char* number,
                    const char* key = storageKey);
ChangeResult remove(Book& book, uint32_t id, const char* key = storageKey);
}
