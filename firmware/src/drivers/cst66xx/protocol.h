#pragma once
#include "report.h"

namespace cst66xx {
constexpr uint32_t disableLowPowerBus = 0xd0000400;
constexpr uint32_t acknowledge = 0xd00002ab;

// Static Port exposes only the existing Wire operations and setup delay.
// IRQ/pending, reset, availability and diagnostics remain in the ESP wrapper.
template<class Port, class Board>
class Protocol {
 public:
  static bool initialize(uint8_t (&info)[50]) {
    writeRegister(disableLowPowerBus);
    Port::delay(1);
    if (!writeRegister(disableLowPowerBus) || !writeRegister(0xd0000000) ||
        !writeRegister(0xd0000c00) || !writeRegister(0xd0000100)) return false;
    return writeRegister(0xd0030000, false) && readBytes(info, sizeof(info)) &&
        info[2] == 0xca && info[3] == 0xca;
  }

  static bool read(touch::Point& point, bool& active) {
    uint8_t report[reportHeader + contactBytes * maxContacts]{};
    constexpr size_t firstRead = reportHeader + contactBytes;
    if (!writeRegister(0xd0070000, false) || !readBytes(report, firstRead)) return false;
    const uint8_t fingers = report[3] & 0x0f;
    const uint8_t keys = report[3] >> 4;
    const unsigned count = fingers + keys;
    if (count > maxContacts ||
        (count > 1 && !readBytes(report + firstRead, (count - 1) * contactBytes))) {
      writeRegister(acknowledge);
      return false;
    }
    // Preserve computation before ACK and output mutation only after ACK success.
    const uint16_t checksum = detail::checksum(report, count);
    if (!writeRegister(acknowledge) || checksum != littleEndian(report) || report[2] != 0xff) return false;
    detail::contacts(report, count, keys, Board::width, Board::height, point, active);
    return true;
  }

 private:
  static bool writeRegister(uint32_t address, bool stop = true) {
    const uint8_t bytes[] = {
        static_cast<uint8_t>(address >> 24), static_cast<uint8_t>(address >> 16),
        static_cast<uint8_t>(address >> 8), static_cast<uint8_t>(address)};
    Port::beginTransmission(Board::address);
    Port::write(bytes, sizeof(bytes));
    return Port::endTransmission(stop) == 0;
  }
  static bool readBytes(uint8_t* bytes, size_t count) {
    if (Port::requestFrom(Board::address, count, true) != count) return false;
    for (size_t i = 0; i < count; ++i) bytes[i] = static_cast<uint8_t>(Port::read());
    return true;
  }
};
}
