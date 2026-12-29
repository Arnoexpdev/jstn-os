#pragma once
#include "fixture.h"
constexpr int INPUT_PULLUP = 2;
constexpr int LOW = 0;
inline void pinMode(int pin, int mode) { keypadfixture::log("pullup",pin,mode); }
inline int digitalRead(int pin) { keypadfixture::log("irq",pin,keypadfixture::irqLow); return !keypadfixture::irqLow; }
inline uint32_t millis() { keypadfixture::log("millis",keypadfixture::now); return keypadfixture::now; }
