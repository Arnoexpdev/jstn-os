#include "platform/power_board.h"
#include "platform/keyboard.h"
#include <Wire.h>
#include <iostream>
#include <esp_sleep.h>
#include "platform/board.h"
namespace busfixture {
bool timerArmed=false, gpioArmed=false;
unsigned attempts=0, arms=0, disarms=0;
}
namespace keyboard {
Health maintain(uint32_t) {
  return busfixture::attempts==1 ? Health::recovered : Health::ready;
}
bool armWake(bool sequence) { assert(sequence); ++busfixture::arms; return true; }
bool takeWakePress() { return busfixture::attempts==4; }
void disarmWake() { ++busfixture::disarms; }
}
void observe() {
  auto b=power_board::readBattery();busfixture::log("battery",b.percent,b.millivolts,static_cast<unsigned>(b.supply),static_cast<unsigned>(b.charge));
}
int main(int argc, char**) {
  if (argc==2) {
    using namespace busfixture;
    levels[board::keyboardInterrupt]=LOW;
    const auto result=power_board::sleepUntilKey();
    assert(result.result==power::SleepResult::keyboard);
    assert(result.rejected==2 && result.completed==2 && result.cause==ESP_SLEEP_WAKEUP_TIMER);
    assert(!timerArmed && !gpioArmed && arms==2 && disarms==1);
    return 0;
  }
  busfixture::i2cBytes={0x10,0x0e,72,0,0x02,0};observe();
  for (unsigned failed=0;failed<4;++failed) {
    busfixture::i2cBytes={0x10,0x0e,72,0,0x02,0};
    busfixture::endCodes={0,0,0,0};busfixture::endCodes[failed]=2;observe();
    busfixture::i2cBytes={0x10,0x0e,72,0,0x02,0};
    busfixture::requests={2,2,1,1};busfixture::requests[failed]=0;observe();
  }
  busfixture::i2cBytes={0x10,0x0e,72,0,0x02,0,0x54};busfixture::endCodes.clear();
  busfixture::log("shutdown",static_cast<unsigned>(power_board::shutdown()));
  assert(!busfixture::locked);
  for (const auto& line:busfixture::trace) std::cout<<line<<'\n';
}
