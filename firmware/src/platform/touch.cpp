#include "touch.h"
#include <Arduino.h>
#include "console.h"
#include "i2c_bus.h"
#include "board.h"
#include "../boards/t-deck-pro/touch.h"
#include "../drivers/cst66xx/protocol.h"

namespace {
bool available = false;
volatile bool pending = false;

void IRAM_ATTR onTouchInterrupt() {
  pending = true;
}

struct NativePort : board_bus::I2cPort<TwoWire> {
  static void delay(unsigned ms) { ::delay(ms); }
};
using TouchProtocol = cst66xx::Protocol<NativePort, board::TouchConfig>;
}

namespace touch {
bool setup() {
  pinMode(board::touchReset, OUTPUT);
  digitalWrite(board::touchReset, LOW);
  delay(10);
  digitalWrite(board::touchReset, HIGH);
  pinMode(board::touchInterrupt, INPUT_PULLUP);
  delay(50);

  uint8_t info[50];
  if (!TouchProtocol::initialize(info)) return false;
  atlasConsole().printf("touch CST66xx chip=%04x size=%ux%u\n", cst66xx::littleEndian(info),
                cst66xx::littleEndian(info + 28), cst66xx::littleEndian(info + 30));
  attachInterrupt(digitalPinToInterrupt(board::touchInterrupt), onTouchInterrupt, FALLING);
  available = true;
  return true;
}

bool read(Point& point, bool& active) {
  if (!available || (!pending && digitalRead(board::touchInterrupt) == HIGH)) {
    return false;
  }
  pending = false;
  return TouchProtocol::read(point, active);
}
}
