#include <cassert>

#include "../src/power/quiesce.h"

int main() {
  using namespace power;
  Quiesce transition;
  assert(transition.check(100, false) == QuiesceResult::waiting);
  assert(transition.check(15099, false) == QuiesceResult::waiting);
  assert(transition.check(15100, false) == QuiesceResult::timedOut);
  // A second request immediately after timeout gets its own deadline.
  assert(transition.check(15101, false) == QuiesceResult::waiting);
  transition.reset();
  assert(transition.check(UINT32_MAX - 999, false) == QuiesceResult::waiting);
  assert(transition.check(500, true) == QuiesceResult::ready);
  transition.reset();
  assert(transition.check(17, true) == QuiesceResult::ready);
}
