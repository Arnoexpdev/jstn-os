#pragma once

#include <cstring>

namespace contacts {
enum class NumberMatch { none, national, exact };

// Compare validated digits with an optional leading plus. Keep the original
// spelling for storage and dialing. A partial suffix never establishes a match.
namespace detail {
inline const char* indianSubscriber(const char* digits, bool plus) {
  const std::size_t length = std::strlen(digits);
  if (length == 12 && !std::strncmp(digits, "91", 2)) {
    digits += 2;
  } else if (plus) {
    return nullptr;
  } else if (length == 14 && !std::strncmp(digits, "0091", 4)) {
    digits += 4;
  } else if (length == 11 && digits[0] == '0') {
    ++digits;
  } else if (length != 10) {
    return nullptr;
  }
  return digits[0] == '0' ? nullptr : digits;
}
}

inline NumberMatch matchNumber(const char* left, const char* right) {
  const bool leftPlus = *left == '+', rightPlus = *right == '+';
  left += leftPlus;
  right += rightPlus;
  if (!std::strcmp(left, right)) return NumberMatch::exact;
  const char* a = detail::indianSubscriber(left, leftPlus);
  const char* b = detail::indianSubscriber(right, rightPlus);
  return a && b && !std::strcmp(a, b) ? NumberMatch::national : NumberMatch::none;
}
}
