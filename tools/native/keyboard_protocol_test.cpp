#include "drivers/tca8418/keyboard.h"
#include <cassert>
#include <deque>
#include <vector>

namespace {
std::deque<uint8_t> fifo;
std::vector<int> trace;
bool beginOk=true;
struct Layout {
  static constexpr uint8_t address=0x34, rows=2, columns=3, altCode=5, symbolCode=6;
  static char hint(unsigned code) { return 'a'+code-1; }
  static char plain(unsigned code) { return code==2 ? '\n' : code==3 ? ' ' : 'a'; }
  static char symbol(unsigned) { return '#'; }
};
struct Port {
  static bool begin(uint8_t a) { assert(a==0x34);trace.push_back(1);return beginOk; }
  static bool matrix(uint8_t r,uint8_t c) { assert(r==2 && c==3);trace.push_back(2);return true; }
  static void disableInterrupts() { trace.push_back(3); }
  static void writeRegister(uint8_t r,uint8_t v) {
    if (r>=0x20 && r<=0x22) assert(v==0);
    if (r==1) assert(v==0xa9);
    if (r==2) assert(v==1);
    trace.push_back(100+r);
  }
  static uint8_t readRegister(uint8_t r) { assert(r==1);trace.push_back(4);return 0xa8; }
  static void flush() { trace.push_back(5);fifo.clear(); }
  static uint8_t available() { trace.push_back(6);return fifo.size(); }
  static uint8_t getEvent() { assert(!fifo.empty());trace.push_back(7);auto r=fifo.front();fifo.pop_front();return r; }
  static void configureInterrupt() { trace.push_back(8); }
  static bool interruptLow() { trace.push_back(9);return false; }
  static uint32_t nowMs() { trace.push_back(10);return 123; }
};
using Driver=tca8418::Driver<Port,Layout>;
}
int main() {
  Driver driver;
  keyboard::Event e{77,7,9,true};
  assert(!driver.read(e) && !driver.armWake() && !driver.takeWakePress());
  driver.disarmWake();assert(trace.empty());
  beginOk=false;assert(!driver.setup());assert(trace==std::vector<int>{1});
  trace.clear();beginOk=true;assert(driver.setup());
  assert(trace==std::vector<int>({1,2,3,132,133,134,5}));
  for (unsigned raw=0;raw<256;++raw) {
    fifo.push_back(raw);e={77,7,9,true};const bool valid=driver.read(e);
    const unsigned code=raw&0x7f;assert(valid==(code>=1 && code<=6));
    if (valid) { assert(e.code==code && e.pressed==bool(raw&0x80) && e.characterHint==static_cast<char>('a'+code-1)); }
    else assert(e.code==77 && e.characterHint==7 && e.value==9 && e.pressed);
  }
  Driver fresh;assert(fresh.setup());
  fifo.push_back(0x81);assert(fresh.read(e) && e.value=='a');
  fifo.push_back(0x85);assert(fresh.read(e) && e.value=='#');
  fifo.push_back(0x05);assert(fresh.read(e) && e.value=='a');
  fifo.push_back(0x86);assert(fresh.read(e) && e.value=='#');
  fifo.push_back(0x86);assert(fresh.read(e) && e.value=='a'); // Preserve repeated Sym semantics.
  assert(fresh.armWake(true));
  fifo.push_back(0x82);assert(!fresh.takeWakePress());
  fifo.push_back(0x83);assert(fresh.takeWakePress());
  fifo.push_back(0x83);assert(!fresh.takeWakePress());
  fresh.disarmWake();
}
