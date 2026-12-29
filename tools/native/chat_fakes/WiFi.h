#pragma once
#include <cstddef>
#include <cstdint>

uint32_t millis();
inline int pdMS_TO_TICKS(int ms) { return ms; }
void vTaskDelay(int);

struct WiFiClient {
  bool connect(const char*, int, int);
  void setTimeout(int) {}
  void stop() {}
  size_t write(const uint8_t*, size_t) { return 0; }
  bool available() { return false; }
  bool connected() { return false; }
  int read(uint8_t*, size_t) { return -1; }
};
