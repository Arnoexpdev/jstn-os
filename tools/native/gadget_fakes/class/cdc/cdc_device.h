#pragma once
#include <cassert>
#include <string>
static std::string output;
static size_t room;
static bool connected;
inline bool tud_cdc_connected() { return connected; }
inline size_t tud_cdc_write_available() { return room; }
inline size_t tud_cdc_write(const uint8_t* bytes, size_t size) {
  assert(size <= room);
  output.append(reinterpret_cast<const char*>(bytes), size);
  room -= size;
  return size;
}
inline void tud_cdc_write_flush() {}
