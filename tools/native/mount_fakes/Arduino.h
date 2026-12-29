#pragma once
#include <cstddef>
#include <cstdint>
struct MountFixtureSerial {
  void println(const char* text);
  void printf(const char* format, ...);
};
extern MountFixtureSerial Serial;
