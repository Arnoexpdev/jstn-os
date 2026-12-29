#pragma once

#include <stddef.h>
#include <stdint.h>

namespace records {
constexpr size_t maxPageSize = 8;

template <class Value>
struct Entry {
  uint32_t id = 0;
  Value value;
};

template <class Value>
struct Page {
  Entry<Value> entries[maxPageSize];
  size_t count = 0;
  uint32_t next = 0;
  bool more = false;
};

}
