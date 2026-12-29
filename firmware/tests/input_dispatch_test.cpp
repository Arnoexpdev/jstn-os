#include "../src/shell/input_dispatch.h"

#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

struct Recorded {
  shell::InputEvent events[32]{};
  size_t count = 0;
  size_t stopAfter = 0;
};

shell::DrainControl collect(const shell::InputEvent& event, void* context) {
  auto* rec = static_cast<Recorded*>(context);
  assert(rec->count < 32);
  rec->events[rec->count++] = event;
  if (rec->stopAfter > 0 && rec->count >= rec->stopAfter) {
    return shell::DrainControl::stop;
  }
  return shell::DrainControl::next;
}

void testOrderingAndWraparound() {
  shell::InputDispatcher disp;
  assert(disp.empty());

  for (uint8_t round = 0; round < 3; ++round) {
    for (uint8_t i = 0; i < 10; ++i) {
      const char ch = static_cast<char>('a' + i);
      assert(disp.pushKey(100 + round * 20 + i, static_cast<uint8_t>(i + 1), ch, true, i) ==
             shell::PushOutcome::queued);
    }
    assert(disp.size() == 10);

    Recorded rec;
    const size_t firstBatch = disp.drain(150 + round * 20, shell::InputDispatcher::maxDrainPerTick,
                                         collect, &rec);
    assert(firstBatch == shell::InputDispatcher::maxDrainPerTick);
    assert(disp.size() == 2);

    const size_t secondBatch = disp.drain(150 + round * 20, shell::InputDispatcher::maxDrainPerTick,
                                          collect, &rec);
    assert(secondBatch == 2);
    assert(disp.empty());
    assert(rec.count == 10);
    for (size_t i = 0; i < 10; ++i) {
      assert(rec.events[i].type == shell::InputType::key);
      assert(rec.events[i].code == i + 1);
      assert(rec.events[i].value == static_cast<char>('a' + i));
    }
  }
  assert(disp.counters().enqueued == 30);
  assert(disp.counters().dispatched == 30);
  assert(disp.counters().highWater == 10);
  assert(disp.consumeResync() == 0);
}

void testTouchCoalescingPreservesEdges() {
  shell::InputDispatcher disp;
  assert(disp.pushTouch(10, 10, 36, true) == shell::PushOutcome::queued);
  assert(disp.pushTouch(12, 30, 40, true) == shell::PushOutcome::queued);
  assert(disp.pushTouch(14, 50, 60, true) == shell::PushOutcome::coalesced);
  assert(disp.pushTouch(16, 50, 60, false) == shell::PushOutcome::queued);
  assert(disp.size() == 3);

  Recorded rec;
  assert(disp.drain(20, shell::InputDispatcher::maxDrainPerTick, collect, &rec) == 3);
  assert(rec.count == 3);
  assert(rec.events[0].firstTouch && rec.events[0].x == 10 && rec.events[0].y == 36);
  assert(rec.events[1].active && rec.events[1].x == 50 && rec.events[1].y == 60);
  assert(!rec.events[2].active && rec.events[2].x == 50 && rec.events[2].y == 60);
  assert(disp.counters().coalesced == 1);
  assert(disp.counters().enqueued == 3);
  assert(disp.counters().dispatched == 3);

  // A pull from the clock must never arrive as a switch press.
  assert(disp.pushTouch(22, 10, 20, true) == shell::PushOutcome::queued);
  assert(disp.pushTouch(23, 30, 120, true) == shell::PushOutcome::queued);
  assert(disp.pushTouch(24, 60, 160, true) == shell::PushOutcome::coalesced);
  assert(disp.drain(25, 8, collect, &rec) == 2);
  assert(rec.events[3].firstTouch && rec.events[3].y == 20);
  assert(!rec.events[4].firstTouch && rec.events[4].y == 160);
}

void testSaturationAndResync() {
  shell::InputDispatcher disp;
  for (uint8_t i = 0; i < shell::InputDispatcher::capacity; ++i) {
    assert(disp.pushKey(100, static_cast<uint8_t>(i + 1), 'x', (i % 2) == 0) ==
           shell::PushOutcome::queued);
  }
  assert(disp.size() == shell::InputDispatcher::capacity);
  assert(disp.pushKey(101, 99, 'y', false) == shell::PushOutcome::dropped);
  assert(disp.pushTouch(102, 12, 34, true) == shell::PushOutcome::dropped);
  assert(disp.counters().dropped == 2);
  assert(disp.counters().resyncs == 2);
  assert(disp.counters().highWater == shell::InputDispatcher::capacity);

  const uint8_t flags = disp.consumeResync();
  assert((flags & shell::InputDispatcher::resyncKey) != 0);
  assert((flags & shell::InputDispatcher::resyncTouch) != 0);
  assert(disp.consumeResync() == 0);
}

void testDeadlineExpiryAndStopControl() {
  shell::InputDispatcher disp(500);
  assert(disp.pushKey(100, 1, 'a', true) == shell::PushOutcome::queued);
  assert(disp.pushKey(700, 2, 'b', true) == shell::PushOutcome::queued);
  assert(disp.pushKey(750, 3, 'c', false) == shell::PushOutcome::queued);

  Recorded rec;
  rec.stopAfter = 1;
  const size_t drained = disp.drain(800, shell::InputDispatcher::maxDrainPerTick, collect, &rec);
  assert(drained == 1);
  assert(rec.count == 1);
  assert(rec.events[0].code == 2);
  assert(disp.counters().expired == 1);
  assert(disp.consumeResync() == shell::InputDispatcher::resyncKey);
  assert(disp.size() == 1);

  assert(disp.drain(810, shell::InputDispatcher::maxDrainPerTick, collect, &rec) == 1);
  assert(rec.count == 2 && rec.events[1].code == 3);
  assert(disp.empty());
}

void testUnavailableInputLeavesQueueClean() {
  shell::InputDispatcher disp;
  const bool keyboardAvailable = false;
  const bool touchAvailable = false;
  if (keyboardAvailable) {
    disp.pushKey(10, 1, 'a', true);
  }
  if (touchAvailable) {
    disp.pushTouch(10, 0, 0, true);
  }
  Recorded rec;
  assert(disp.drain(10, shell::InputDispatcher::maxDrainPerTick, collect, &rec) == 0);
  assert(disp.empty());
  assert(disp.counters().enqueued == 0);
  assert(disp.counters().dispatched == 0);
  assert(disp.counters().dropped == 0);
}

void testCallScreenChanges() {
  shell::InputDispatcher disp;
  disp.pushTouch(1, 120, 230, true, 10, 7);
  disp.pushTouch(2, 126, 230, true, 11, 7);
  disp.pushTouch(3, 145, 230, true, 12, 7);
  disp.pushTouch(4, 145, 230, true, 13, 8);
  disp.pushTouch(5, 145, 230, false, 14, 8);
  disp.pushKey(6, 1, '\b', true, 15, 9);
  Recorded rec;
  assert(disp.drain(7, 8, collect, &rec) == 5);
  assert(rec.events[0].firstTouch && rec.events[0].x == 120 && rec.events[0].callEpoch == 7);
  assert(!rec.events[1].firstTouch && rec.events[1].x == 145 && rec.events[1].callEpoch == 7);
  assert(!rec.events[2].firstTouch && rec.events[2].callEpoch == 8);
  assert(!rec.events[3].active && rec.events[4].callEpoch == 9);
}

}  // namespace

int main() {
  testOrderingAndWraparound();
  testTouchCoalescingPreservesEdges();
  testSaturationAndResync();
  testDeadlineExpiryAndStopControl();
  testUnavailableInputLeavesQueueClean();
  testCallScreenChanges();
  return 0;
}
