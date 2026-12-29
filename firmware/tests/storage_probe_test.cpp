#include <cassert>

#include "../src/os/storage/probe.h"

namespace {
struct FakeBus {
  bool locked = false;
  unsigned transactions = 0;

  void beginTransaction(int) {
    assert(!locked);
    locked = true;
    ++transactions;
  }

  void endTransaction() {
    assert(locked);
    locked = false;
  }
};

void simulatedRemoval(FakeBus& bus) {
  storage_probe::BusLease<FakeBus, int> lease(bus, 0);
  assert(bus.locked);
  // A missing card has no response. The next client still gets the bus.
}
}

int main() {
  const uint8_t erased[] = {0xff, 0xff};
  const uint8_t programmed[] = {0xff, 0x00};
  assert(storage_probe::erased(erased, sizeof(erased)));
  assert(!storage_probe::erased(programmed, sizeof(programmed)));

  storage_probe::ReadBurst burst;
  burst.start(0);
  assert(!burst.active());
  burst.start(2);
  assert(burst.active() && burst.sector() == 0);
  burst.finishRead(true);
  assert(burst.active() && burst.sector() == 1);
  burst.finishRead(false);
  assert(!burst.active() && burst.sector() == 1);
  burst.start(100000);
  for (uint32_t sector = 0; sector < 128; ++sector) {
    assert(burst.active() && burst.sector() == sector);
    burst.finishRead(true);
  }
  assert(!burst.active());
  burst.start(1);
  assert(burst.active() && burst.sector() == 0);
  burst.finishRead(true);
  assert(!burst.active());

  FakeBus bus;
  simulatedRemoval(bus);
  assert(!bus.locked);
  {
    storage_probe::BusLease<FakeBus, int> panel(bus, 0);
    assert(bus.locked && bus.transactions == 2);
  }
  assert(!bus.locked);
}
