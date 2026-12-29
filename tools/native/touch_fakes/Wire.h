#pragma once
#include "Arduino.h"
struct TwoWire {
  void beginTransmission(uint8_t address) { touchfixture::log("begin",address);assert(address==0x1a); }
  size_t write(const uint8_t* data,size_t count) {
    assert(count==4);uint32_t address=0;for (size_t i=0;i<count;++i) address=(address<<8)|data[i];
    touchfixture::log("register",address,count);return touchfixture::written;
  }
  int endTransmission(bool stop) {
    int result=0;if (!touchfixture::endCodes.empty()) { result=touchfixture::endCodes.front();touchfixture::endCodes.pop_front(); }
    touchfixture::log("end",stop,result);return result;
  }
  size_t requestFrom(uint8_t address,size_t count,bool stop) {
    assert(address==0x1a && !touchfixture::replies.empty());touchfixture::log("request",count,stop);
    auto response=touchfixture::replies.front();touchfixture::replies.pop_front();
    touchfixture::reading.assign(response.bytes.begin(),response.bytes.end());
    if (touchfixture::interruptOnRequest) { assert(touchfixture::handler);touchfixture::handler();touchfixture::interruptOnRequest=false; }
    return response.returned;
  }
  int read() {
    int byte=-1;if (!touchfixture::reading.empty()) { byte=touchfixture::reading.front();touchfixture::reading.pop_front(); }
    touchfixture::log("read",static_cast<unsigned>(byte));return byte;
  }
};
extern TwoWire Wire;
