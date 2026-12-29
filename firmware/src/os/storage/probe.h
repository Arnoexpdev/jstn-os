#pragma once

#include <stddef.h>
#include <stdint.h>
#include "../hal/spi_lease.h"

namespace storage_probe {
inline bool erased(const uint8_t* bytes, size_t size) {
  for (size_t index = 0; index < size; ++index) {
    if (bytes[index] != 0xff) return false;
  }
  return true;
}

class ReadBurst {
 public:
  void start(uint32_t sectors) {
    sector_ = 0;
    remaining_ = sectors < 128 ? sectors : 128;
  }

  bool active() const { return remaining_ != 0; }
  uint32_t sector() const { return sector_; }

  void finishRead(bool ok) {
    if (!active()) return;
    if (ok) {
      ++sector_;
      --remaining_;
    } else {
      remaining_ = 0;
    }
  }

 private:
  uint32_t sector_ = 0;
  uint32_t remaining_ = 0;
};

template<class Bus, class Settings>
using BusLease = spi::Lease<Bus, Settings>;
}
