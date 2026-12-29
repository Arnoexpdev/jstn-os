#include "keyboard.h"
#include <Adafruit_TCA8418.h>
#include "i2c_bus.h"
#include "board.h"
#include "../boards/t-deck-pro/keyboard.h"
#include "../drivers/tca8418/keyboard.h"

namespace {
Adafruit_TCA8418 keypad;
struct NativePort {
  static bool begin(uint8_t address) { return keypad.begin(address, &board_bus::i2c()); }
  static bool matrix(uint8_t rows, uint8_t columns) { return keypad.matrix(rows, columns); }
  static void disableInterrupts() { keypad.disableInterrupts(); }
  static void writeRegister(uint8_t reg, uint8_t value) { keypad.writeRegister(reg, value); }
  static uint8_t readRegister(uint8_t reg) { return keypad.readRegister(reg); }
  static void flush() {
    // The vendor flush loops until a zero read. Bound a stuck event register
    // to the physical FIFO depth, including during unattended recovery.
    for (unsigned i = 0; i < 10 && keypad.available(); ++i) keypad.getEvent();
    keypad.readRegister(TCA8418_REG_GPIO_INT_STAT_1);
    keypad.readRegister(TCA8418_REG_GPIO_INT_STAT_2);
    keypad.readRegister(TCA8418_REG_GPIO_INT_STAT_3);
    keypad.writeRegister(TCA8418_REG_INT_STAT, TCA8418_REG_STAT_K_INT |
                         TCA8418_REG_STAT_GPI_INT | TCA8418_REG_STAT_OVR_FLOW_INT);
  }
  static uint8_t available() { return keypad.available(); }
  static uint8_t getEvent() { return keypad.getEvent(); }
  static void configureInterrupt() { pinMode(board::keyboardInterrupt, INPUT_PULLUP); }
  static bool interruptLow() { return digitalRead(board::keyboardInterrupt) == LOW; }
  static uint32_t nowMs() { return millis(); }
};
static_assert(tca8418::configuration == TCA8418_REG_CFG, "Pinned TCA8418 register changed");
static_assert(tca8418::gpioEvents1 == TCA8418_REG_GPI_EM_1, "Pinned TCA8418 register changed");
static_assert(tca8418::gpioEvents2 == TCA8418_REG_GPI_EM_2, "Pinned TCA8418 register changed");
static_assert(tca8418::gpioEvents3 == TCA8418_REG_GPI_EM_3, "Pinned TCA8418 register changed");
static_assert(tca8418::keyEventInterrupt == TCA8418_REG_CFG_KE_IEN, "Pinned TCA8418 register changed");
static_assert(tca8418::interruptStatus == TCA8418_REG_INT_STAT, "Pinned TCA8418 register changed");
static_assert(tca8418::keyEventStatus == TCA8418_REG_STAT_K_INT, "Pinned TCA8418 register changed");
tca8418::Driver<NativePort, board::KeyboardLayout> driver;
bool online = false;
bool suspect = false;
uint32_t lastCheck = 0;

bool matrixOk() {
  // matrix() checks dimensions only. Each expected mask is nonzero, so a
  // failed vendor read (zero) cannot masquerade as an idle, working matrix.
  static_assert(board::KeyboardLayout::rows == 4 && board::KeyboardLayout::columns == 10,
                "Recheck keypad matrix masks");
  return keypad.readRegister(TCA8418_REG_KP_GPIO_1) == 0x0f &&
         keypad.readRegister(TCA8418_REG_KP_GPIO_2) == 0xff &&
         (keypad.readRegister(TCA8418_REG_KP_GPIO_3) & 0x03) == 0x03;
}
}

namespace keyboard {
bool setup() {
  suspect = false;
  online = driver.setup() && matrixOk() && keypad.available() == 0;
  return online;
}

Health maintain(uint32_t now) {
  if (now - lastCheck < 1000) return online ? Health::ready : Health::unavailable;
  lastCheck = now;
  if (online) {
    const bool overflow = keypad.readRegister(TCA8418_REG_INT_STAT) & TCA8418_REG_STAT_OVR_FLOW_INT;
    if (!overflow && matrixOk()) {
      suspect = false;
      return Health::ready;
    }
    // A single transient I2C failure must not flush a valid typing sequence.
    if (!overflow && !suspect) {
      suspect = true;
      return Health::ready;
    }
  }
  // A reset or overrun may have lost releases. Never carry held modifiers
  // or a half-completed wake sequence across the new matrix setup.
  driver = {};
  return setup() ? Health::recovered : Health::unavailable;
}

bool read(Event& event) { return online && driver.read(event); }
bool armWake(bool requireSequence) { return online && driver.armWake(requireSequence); }
bool takeWakePress() { return online && driver.takeWakePress(); }
void disarmWake() { if (online) driver.disarmWake(); }
}
