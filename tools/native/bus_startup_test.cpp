#include "platform/board.h"
#include "platform/display.h"
#include <Wire.h>
#include <iostream>
#include "bus-startup.inc"
int main() {
  for (bool result : {true,false}) {
    busfixture::beginOk=result;
    fixture_main();fixture_input_probe();fixture_cellular_probe();
  }
  busfixture::thread=2;display::setup();
  for (int pin : {board::loRaCs,board::loRaReset,board::sdCs,board::displayCs}) assert(busfixture::levels[pin]==HIGH);
  bool full=true;auto& canvas=display::beginFrame(full,0);canvas.nextPage();display::finishFrame();display::powerOff();
  // Recovery init remains on the caller's panel context; no whole-BUSY lease.
  display::beginFrame(full,0);display::finishFrame();display::beginFrame(full,0);
  assert(!busfixture::locked);
  for (const auto& line:busfixture::trace) std::cout<<line<<'\n';
}
