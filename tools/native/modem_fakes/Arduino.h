#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <algorithm>
constexpr int INPUT = 0, OUTPUT = 1, HIGH = 1, LOW = 0, SERIAL_8N1 = 8;
extern std::string pins;
extern uint32_t currentMs;
inline uint32_t millis() { return currentMs; }
inline void pinMode(int pin, int mode) {
  pins += "mode" + std::to_string(pin) + (mode ? "out " : "in ");
}
inline void digitalWrite(int pin, int level) {
  pins += std::to_string(pin) + (level ? "+ " : "- ");
}
struct TestUart {
  std::string rx, tx;
  size_t limit = 4096;
  unsigned reads = 0;
  void setRxBufferSize(int n) { pins += "rx" + std::to_string(n) + " "; }
  void begin(int baud, int format, int rxPin, int txPin) {
    pins += std::to_string(baud) + "/" + std::to_string(format) + "/" +
            std::to_string(rxPin) + "/" + std::to_string(txPin) + " ";
  }
  void end() { pins += "end "; rx.clear(); }
  int available() { return int(rx.size()); }
  int read() {
    if (rx.empty()) return -1;
    ++reads;
    uint8_t value = rx.front();
    rx.erase(0,1);
    return value;
  }
  size_t print(const char* s) {
    size_t n = std::min(std::strlen(s), limit);
    tx.append(s,n);
    return n;
  }
  size_t print(char c) { return write(c); }
  size_t write(uint8_t c) {
    if (!limit) return 0;
    tx += char(c);
    return 1;
  }
};
extern TestUart Serial1;
struct Log {
  unsigned count = 0;
  void printf(const char*, unsigned long) { ++count; }
};
extern Log Serial;
