#pragma once
#include "fixture.h"
#include <cstddef>
#include <cstdio>
constexpr int LOW=0,HIGH=1,OUTPUT=3;
inline void pinMode(int pin,int mode) { busfixture::log("mode",pin,mode); }
inline void digitalWrite(int pin,int value) {
  busfixture::levels[pin]=value;busfixture::log("level",pin,value);
  unsigned selected=0;for (int cs : {3,34,48}) {
    auto current=busfixture::levels.find(cs);if (current!=busfixture::levels.end() && current->second==LOW) ++selected;
  }
  assert(selected<=1);
}
inline int digitalRead(int pin) { busfixture::log("pin",pin);auto p=busfixture::levels.find(pin);return p==busfixture::levels.end()?HIGH:p->second; }
inline unsigned long micros() { return busfixture::timeUs++; }
inline unsigned long millis() { return busfixture::timeUs/1000; }
inline void delay(unsigned ms) { assert(!busfixture::locked);busfixture::log("delay",ms);busfixture::timeUs+=ms*1000; }
struct BusSerial {
  template<class... Args> void printf(const char* format,Args... args) {
    char text[256];std::snprintf(text,sizeof(text),format,args...);busfixture::trace.push_back(text);
  }
  void println(const char* text) { busfixture::trace.push_back(text); }
};
extern BusSerial Serial;
