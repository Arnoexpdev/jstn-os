#pragma once
#include "Arduino.h"
constexpr int MSBFIRST=1,SPI_MODE0=0;
struct SPISettings {
  unsigned hz,order,mode;
  SPISettings(unsigned h,unsigned o,unsigned m):hz(h),order(o),mode(m) {}
};
struct SPIClass {
  void begin(int sck,int miso,int mosi,int cs) { assert(!busfixture::locked);busfixture::log("spi.begin",sck,miso,mosi,cs); }
  void beginTransaction(const SPISettings& s) { assert(!busfixture::locked);busfixture::locked=true;busfixture::log("spi.acquire",s.hz,s.order,s.mode); }
  void endTransaction() { assert(busfixture::locked);busfixture::log("spi.release");busfixture::locked=false; }
  uint8_t transfer(uint8_t byte) { assert(busfixture::locked);++busfixture::transfers;busfixture::log("spi.byte",byte);return busfixture::replyAt==busfixture::transfers?1:0xff; }
};
extern SPIClass SPI;
