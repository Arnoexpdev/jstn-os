#include "platform/console.h"
#include <cassert>

int main() {
  auto& console = atlasConsole();
  assert(!console.pump() && !console.availableForWrite());
  connected = true;
  assert(console.pump());
  const int capacity = console.availableForWrite();
  for (int i = 0; i < capacity; ++i)
    assert(console.write(uint8_t('a' + i % 26)) == 1);
  for (int i = 0; i < 1000; ++i) {
    assert(!console.pump());
    assert(!console.write('x') && !console.availableForWrite());
  }
  assert(output.empty());
  for (int i = 0; i < capacity; i += 13) {
    room = 13;
    assert(!console.pump());
  }
  assert(int(output.size()) == capacity && console.availableForWrite() == capacity);
  for (int i = 0; i < capacity; ++i) assert(output[i] == 'a' + i % 26);
  assert(console.write('x') == 1);
  connected = false;
  assert(!console.pump());
  connected = true;
  room = 64;
  assert(console.pump());
  assert(console.availableForWrite() == capacity && int(output.size()) == capacity);
}
