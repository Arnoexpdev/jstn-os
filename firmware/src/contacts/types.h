#pragma once

#include <stddef.h>
#include <stdint.h>

namespace contacts {
constexpr size_t maxEntries = 32;
constexpr size_t nameCapacity = 33;
constexpr size_t numberCapacity = 17;

struct Contact {
  uint32_t id = 0;
  char name[nameCapacity]{};
  char number[numberCapacity]{};
};

}
