#include <cassert>
#include <initializer_list>
#include "../src/cellular/reconnect.h"

int main() {
  cellular::Reconnect retry;
  assert(!retry.takeStart(1));
  retry.request(true);
  assert(retry.takeStart(1));
  retry.failed(10);
  retry.failed(11);
  assert(retry.waiting() && !retry.takeStart(2009));
  assert(retry.takeStart(2010));
  retry.failed(3000);
  assert(!retry.takeStart(6999) && retry.takeStart(7000));
  retry.registered();
  retry.failed(UINT32_MAX - 999);
  assert(!retry.takeStart(999) && retry.takeStart(1000));
  retry.failed(1001);
  retry.request(false);
  assert(!retry.waiting() && !retry.takeStart(50000));
  retry.request(true);
  assert(retry.takeStart(50000));
  uint32_t now = 50000;
  for (uint32_t interval : {2000u, 4000u, 8000u, 16000u, 32000u, 60000u, 60000u}) {
    retry.failed(now);
    assert(!retry.takeStart(now + interval - 1));
    now += interval;
    assert(retry.takeStart(now));
  }
}
