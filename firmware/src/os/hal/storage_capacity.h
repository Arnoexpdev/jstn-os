#pragma once

#include <stddef.h>

namespace storage {
// Existing entry-count DTO. totalEntries == 0 means capacity is unavailable.
struct Capacity {
  size_t freeEntries = 0;
  size_t totalEntries = 0;
};
}
