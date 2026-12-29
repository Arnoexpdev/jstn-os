#pragma once
#include "fixture.h"
#include <cstdio>
#define IRAM_ATTR
constexpr int LOW=0, HIGH=1, INPUT_PULLUP=2, OUTPUT=3, FALLING=4;
inline void pinMode(int pin,int mode) { touchfixture::log("mode",pin,mode); }
inline void digitalWrite(int pin,int level) { touchfixture::log("level",pin,level); }
inline int digitalRead(int pin) {
  touchfixture::log("line",pin,touchfixture::lineHigh);
  if (touchfixture::interruptOnPin) { assert(touchfixture::handler);touchfixture::handler();touchfixture::interruptOnPin=false; }
  return touchfixture::lineHigh;
}
inline void delay(unsigned ms) { touchfixture::log("delay",ms); }
inline int digitalPinToInterrupt(int pin) { touchfixture::log("pin-to-irq",pin);return pin; }
inline void attachInterrupt(int pin,void (*fn)(),int mode) {
  touchfixture::log("attach",pin,mode);touchfixture::handler=fn;
}
struct TouchSerial {
  template<class... Args> void printf(const char* format,Args... args) {
    char text[128];std::snprintf(text,sizeof(text),format,args...);
    touchfixture::trace.push_back(std::string("serial ")+text);
  }
};
extern TouchSerial Serial;
