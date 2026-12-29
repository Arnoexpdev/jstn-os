#include "apps/gadget.h"
#include <cassert>
#include <cstdio>
using namespace gadget;
struct Observer {
  MouseReport last{};
  int sent = 0;
  bool send(KeyboardReport) { return true; }
  bool send(MouseReport r) { ++sent; last=r; return true; }
};
int main() {
  int modifiers=0, button=0, pad=0, scroll=0;
  for (int y=0; y<320; ++y) for (int x=0; x<240; ++x) {
    Observer io;
    Controller<Observer> test(io);
    test.poll(true,1,0);
    test.start();
    test.touch(x,y,true,true,1);
    bool left = 12<=x && x<=116 && 271<=y && y<=310;
    bool right= 123<=x && x<=227 && 271<=y && y<=310;
    bool surface = 12<=x && x<=187 && 116<=y && y<=264;
    bool strip=194<=x && x<=227 && 116<=y && y<=264;
    uint8_t expected=0;
    if(76<=y && y<=109){
      if(12<=x && x<=62) expected=2;
      if(67<=x && x<=117) expected=1;
      if(122<=x && x<=172) expected=4;
      if(177<=x && x<=227) expected=8;
    }
    assert(test.view().modifiers==expected);
    assert(io.sent==int(left || right));
    assert(io.last.buttons==(left ? 1 : right ? 2 : 0));
    test.touch(120,96,true,false,2);
    assert(test.view().modifiers==expected);
    if (surface || left) {
      assert(io.last.buttons == int(left) && io.last.y<0);
      assert(io.last.wheel==0);
    } else if (strip) {
      assert(io.last.wheel>0 && io.last.buttons==0 && io.last.y==0);
    } else assert(io.sent==int(right));
    test.touch(20,290,true,false,3);
    assert(test.view().modifiers==expected);
    assert(io.last.buttons==(left ? 1 : right ? 2 : 0));
    test.touch(0,0,false,false,4);
    assert(!io.last.buttons);
    if(!surface && !strip && !left && !right) assert(!io.sent);
    modifiers+=!!expected;
    button+=left || right;
    pad+=surface;
    scroll+=strip;
  }
  printf("PASS 76800 starts, modifier %d, mouse buttons %d, pad %d, scroll %d\n",modifiers,button,pad,scroll);
}
