#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
struct Print {
  virtual int availableForWrite() = 0;
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t*, size_t) = 0;
};
struct SerialStub {
  void begin(unsigned long) {}
  void setTxTimeoutMs(uint32_t) {}
};
static SerialStub Serial;
