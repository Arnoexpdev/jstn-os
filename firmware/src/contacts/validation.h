#pragma once

#include "types.h"

namespace contacts {
namespace detail {
inline bool validName(const char* name) {
  if (name == nullptr) {
    return false;
  }
  bool nonSpace = false;
  for (size_t i = 0; i < contacts::nameCapacity; ++i) {
    if (name[i] == '\0') {
      return nonSpace;
    }
    if (name[i] < ' ' || name[i] > '~') {
      return false;
    }
    nonSpace = nonSpace || name[i] != ' ';
  }
  return false;
}

inline bool validNumber(const char* number) {
  if (number == nullptr) {
    return false;
  }
  const size_t start = number[0] == '+' ? 1 : 0;
  for (size_t i = start; i < contacts::numberCapacity; ++i) {
    if (number[i] == '\0') {
      return i - start >= 3 && i - start <= 15;
    }
    if (number[i] < '0' || number[i] > '9') {
      return false;
    }
  }
  return false;
}

}
}
