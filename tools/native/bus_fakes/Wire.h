#pragma once
#include "Arduino.h"
struct TwoWire {
  bool begin(int sda,int scl) { busfixture::log("i2c.begin",sda,scl);return busfixture::beginOk; }
  void setTimeOut(unsigned ms) { busfixture::log("i2c.timeout",ms); }
  void beginTransmission(uint8_t address) { busfixture::log("i2c.address",address); }
  size_t write(uint8_t byte) { busfixture::log("i2c.byte",byte);return 1; }
  size_t write(const uint8_t* bytes,size_t size) { for (size_t i=0;i<size;++i) write(bytes[i]);return size; }
  uint8_t endTransmission(bool stop=true) {
    int r=0;if (!busfixture::endCodes.empty()) {r=busfixture::endCodes.front();busfixture::endCodes.pop_front();}
    busfixture::log("i2c.end",stop,r);return r;
  }
  size_t requestFrom(uint8_t address,size_t size,bool stop) {
    busfixture::log("i2c.request",address,size,stop);int result=size;
    if (!busfixture::requests.empty()) {result=busfixture::requests.front();busfixture::requests.pop_front();}return result;
  }
  int read() { int r=-1;if (!busfixture::i2cBytes.empty()) {r=busfixture::i2cBytes.front();busfixture::i2cBytes.pop_front();}busfixture::log("i2c.read",r);return r; }
};
extern TwoWire Wire;
