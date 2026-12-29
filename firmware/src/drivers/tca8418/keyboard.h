#pragma once
#include "../../os/hal/keyboard.h"

namespace tca8418 {
constexpr uint8_t configuration = 0x01;
constexpr uint8_t interruptStatus = 0x02;
constexpr uint8_t gpioEvents1 = 0x20, gpioEvents2 = 0x21, gpioEvents3 = 0x22;
constexpr uint8_t keyEventInterrupt = 0x01, keyEventStatus = 0x01;

// Port preserves the existing vendor API plus board IRQ/clock operations.
// Static binding adds no virtual calls, bus initialization or transport owner.
template<class Port, class Layout>
class Driver {
 public:

  bool setup() {
    available = Port::begin(Layout::address) && Port::matrix(Layout::rows, Layout::columns);
    if (available) {
      // The library enables GPIO events on every pin. This driver uses only the
      // key matrix and shares the FIFO with those unused GPIO inputs.
      Port::disableInterrupts();
      Port::writeRegister(gpioEvents1, 0);
      Port::writeRegister(gpioEvents2, 0);
      Port::writeRegister(gpioEvents3, 0);
      Port::flush();
      heldKeys = {};
    }
    return available;
  }

  bool read(keyboard::Event& event) {
    if (!available || Port::available() <= 0) {
      return false;
    }

    const int raw = Port::getEvent();
    const int code = raw & 0x7f;
    if (code < 1 || code > Layout::rows * Layout::columns) {
      return false;
    }

    const bool pressed = (raw & 0x80) != 0;
    heldKeys.update(static_cast<uint8_t>(code), pressed);
    if (code == Layout::altCode) {
      altHeld = pressed;
    }
    if (code == Layout::symbolCode && pressed) {
      symbolsLocked = !symbolsLocked;
    }
    const char value = altHeld || symbolsLocked ? Layout::symbol(code) : Layout::plain(code);
    event = {static_cast<uint8_t>(code), Layout::hint(code), value, pressed};
    return true;
  }

  bool armWake(bool requireSequence = false) {
    if (!available) {
      return false;
    }
    Port::configureInterrupt();
    takeWakePress();
    wakeSequence = {};
    requireWakeSequence = requireSequence;
    const auto config = Port::readRegister(configuration);
    Port::writeRegister(configuration, config | keyEventInterrupt);
    if (Port::interruptLow()) {
      // Timer polling can still qualify the key sequence.
      Port::disableInterrupts();
      return false;
    }
    return true;
  }

  bool takeWakePress() {
    if (!available) {
      return false;
    }
    bool pressed = false;
    bool hadEvent = false;
    for (unsigned i = 0; i < kFifoCapacity && Port::available() > 0; ++i) {
      const uint8_t raw = Port::getEvent();
      const unsigned code = raw & 0x7f;
      hadEvent = true;
      if (code >= 1 && code <= Layout::rows * Layout::columns) {
        const bool newPress = heldKeys.update(static_cast<uint8_t>(code), (raw & 0x80) != 0);
        if (newPress && (!requireWakeSequence || wakeSequence.press(Layout::plain(code), Port::nowMs()))) {
          pressed = true;
        }
      }
    }
    if (hadEvent || Port::interruptLow()) {
      // Acknowledge the keypad interrupt without discarding events that
      // arrived while the FIFO was being drained.
      Port::writeRegister(interruptStatus, keyEventStatus);
    }
    return pressed;
  }

  void disarmWake() {
    if (!available) return;
    Port::disableInterrupts();
    takeWakePress();
    requireWakeSequence = false;
    wakeSequence = {};
    altHeld = false;
  }

 private:
  static constexpr unsigned kFifoCapacity = 10;
  keyboard::HeldKeys heldKeys;
  keyboard::WakeSequence wakeSequence;
  bool available = false;
  bool altHeld = false;
  bool symbolsLocked = false;
  bool requireWakeSequence = false;
};
}
