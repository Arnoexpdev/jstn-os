#include "platform/keyboard.h"
#include <Adafruit_TCA8418.h>
#include <algorithm>
#include <iostream>
#include <limits>

TwoWire Wire;
namespace keypadfixture {
std::deque<uint8_t> fifo;
std::vector<std::string> trace;
bool beginOk=true, matrixOk=true, irqLow=false;
uint8_t config=0x90, arriveOnAck=0, rowsMask=15, status=0;
bool stuck=false;
uint32_t now=0;
}
using namespace keypadfixture;
void push(uint8_t code, bool pressed=true) { fifo.push_back(code|(pressed?0x80:0)); }
bool event() {
  keyboard::Event e{77,7,9,true};const bool result=keyboard::read(e);
  trace.push_back("output "+std::to_string(result)+" "+std::to_string(e.code)+" "+
      std::to_string(static_cast<unsigned char>(e.characterHint))+" "+
      std::to_string(static_cast<unsigned char>(e.value))+" "+std::to_string(e.pressed));
  if (!result) assert(e.code==77 && e.characterHint==7 && e.value==9 && e.pressed);
  return result;
}
void wake(bool expected) {
  const bool result=keyboard::takeWakePress();log("wake",result);assert(result==expected);
}
int main(int argc, char** argv) {
  assert(argc==2);const std::string scenario=argv[1];
  if (scenario=="recovery") {
    using keyboard::Health;
    using keyboard::maintain;
    beginOk=false;
    assert(!keyboard::setup());
    beginOk=true;
    assert(maintain(999)==Health::unavailable && maintain(1000)==Health::recovered);
    push(30); assert(event());
    rowsMask=0;
    assert(maintain(2000)==Health::ready);
    rowsMask=15;
    assert(maintain(3000)==Health::ready);
    keyboard::Event key{};
    push(1); assert(keyboard::read(key) && key.value=='@');
    rowsMask=0;
    assert(maintain(4000)==Health::ready && maintain(5000)==Health::unavailable);
    push(1); assert(!event());
    rowsMask=15;
    assert(maintain(5999)==Health::unavailable && maintain(6000)==Health::recovered);
    assert(fifo.empty());
    push(1); assert(keyboard::read(key) && key.value=='p');
    assert(keyboard::armWake(true));
    push(21); wake(false);
    status=TCA8418_REG_STAT_OVR_FLOW_INT;
    assert(maintain(7000)==Health::recovered && !status);
    assert(keyboard::armWake(true));
    push(33); wake(false); push(33,false); push(21); push(33); wake(true);
    keyboard::disarmWake();
    beginOk=false;
    assert(!keyboard::setup());
    assert(maintain(UINT32_MAX-20)==Health::unavailable);
    beginOk=true;
    assert(maintain(5)==Health::unavailable && maintain(1000)==Health::recovered);
    trace.clear();
    stuck=true; push(1);
    assert(!keyboard::setup());
    assert(std::count(trace.begin(),trace.end(),"event 129 0")==10);
    return 0;
  }
  if (scenario=="begin-failure" || scenario=="matrix-failure") {
    beginOk=scenario!="begin-failure";matrixOk=false;
    assert(!keyboard::setup());push(1);assert(!event());assert(!keyboard::armWake());wake(false);keyboard::disarmWake();assert(fifo.size()==1);
  } else {
    push(1);assert(keyboard::setup());assert(fifo.empty());
    if (scenario.find("mapping-")==0) {
      if (scenario=="mapping-alt" || scenario=="mapping-both") { push(30);assert(event()); }
      if (scenario=="mapping-symbol" || scenario=="mapping-both") { push(32);assert(event()); }
      const bool wantAlt=scenario=="mapping-alt" || scenario=="mapping-both";
      const bool wantSymbols=scenario=="mapping-symbol" || scenario=="mapping-both";
      bool symbols=wantSymbols;
      // Establish each modifier state before every byte, including modifier bytes.
      for (unsigned raw=0;raw<256;++raw) {
        push(30,false);assert(event());
        if (symbols!=wantSymbols) { push(32);assert(event());symbols=wantSymbols; }
        if (wantAlt) { push(30);assert(event()); }
        fifo.push_back(raw);const bool result=event();const unsigned code=raw&0x7f;
        assert(result==(code>=1 && code<=40));
        if (code==32 && (raw&0x80)) symbols=!symbols;
      }
    } else if (scenario=="held-modifiers") {
      push(30);assert(event());push(1);assert(event());push(30,false);assert(event());
      push(32);assert(event());push(32);assert(event()); // Preserve repeated Sym toggles.
      push(21);assert(event());push(33);assert(event());
      assert(keyboard::armWake());push(21);wake(false);push(21,false);wake(false);push(21);wake(true);
      push(32);assert(event());keyboard::disarmWake();assert(keyboard::setup());push(1);assert(event()); // Setup does not clear symbol lock.
    } else if (scenario=="drain-ack") {
      assert(keyboard::armWake());
      for (unsigned i=0;i<12;++i) fifo.push_back(i%2 ? 0 : 0x80|1);
      arriveOnAck=0x80|2;wake(true);assert(fifo.size()==3);wake(true);assert(fifo.empty());
      const auto start=trace.size();wake(false);assert(trace.size()==start+3); // available, IRQ, result; no ACK.
      irqLow=true;wake(false);assert(!keyboard::armWake(true));keyboard::disarmWake();
    } else if (scenario=="sequence-wrap") {
      assert(keyboard::armWake(true));
      now=std::numeric_limits<uint32_t>::max()-10;push(21);wake(false);
      push(21);wake(false);now=10;push(33);wake(true);
      push(21,false);push(33,false);wake(false);
      now=100;push(21);wake(false);now=4100;push(33);wake(false);
      push(21,false);push(33,false);wake(false);
      now=5000;push(21);wake(false);push(1);wake(false);push(33);wake(false);
      keyboard::disarmWake();
    } else if (scenario=="setup-lifecycle") {
      push(30);assert(event());push(32);assert(event());assert(keyboard::setup());push(1);assert(event());
      beginOk=false;assert(!keyboard::setup());push(21);assert(!event());wake(false);
      beginOk=true;assert(keyboard::setup());assert(fifo.empty());
      push(21);assert(event());assert(keyboard::armWake(true));push(33);wake(false); // Arming resets sequence after drain.
      keyboard::disarmWake();push(1);assert(event());
    } else assert(false);
  }
  for (const auto& line:trace) std::cout<<line<<'\n';
}
