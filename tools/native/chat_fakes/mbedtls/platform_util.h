#pragma once
#include <cstring>
inline void mbedtls_platform_zeroize(void* data, size_t length) { std::memset(data, 0, length); }
