#pragma once
#include <Arduino.h>
#include "console.h"
#include "board.h"
#include "../cellular/modem_port.h"

namespace modem_port {
inline void key(bool down) {
  digitalWrite(board::cellularPowerKey, down ? HIGH : LOW);
}

inline void setup() {
#ifdef ATLAS_STANDBY_TRIAL
  pinMode(board::cellularRi, INPUT);
#endif
  pinMode(board::cellularPowerKey, OUTPUT);
  pinMode(board::cellularEnable, OUTPUT);
  key(false);
  digitalWrite(board::cellularEnable, LOW);
}

inline void open() {
  // DTR must be low before the modem rail comes up.
  pinMode(board::cellularDtr, OUTPUT);
  digitalWrite(board::cellularDtr, LOW);
  Serial1.setRxBufferSize(8192);
  Serial1.begin(115200, SERIAL_8N1, board::cellularUartRx, board::cellularUartTx);
  digitalWrite(board::cellularEnable, HIGH);
}

#ifdef ATLAS_MAPS_DEVICE
inline size_t writeData(const uint8_t* bytes, size_t length) {
  return Serial1.write(bytes, length);
}
#endif

inline void close() {
  Serial1.end();
  digitalWrite(board::cellularEnable, LOW);
  pinMode(board::cellularDtr, INPUT);
}

const cellular::ModemPort binding{
  open, close, key,
  [] { return Serial1.available(); },
  [] { return Serial1.read(); },
  [](const char* text, uint8_t terminator) {
    Serial1.print(text);
    Serial1.write(terminator);
  },
  [] { return static_cast<uint32_t>(millis()); },
  [](uint32_t count) {
    atlasConsole().printf("modem rx_line_overflow=%lu\n", static_cast<unsigned long>(count));
  }
};
}
