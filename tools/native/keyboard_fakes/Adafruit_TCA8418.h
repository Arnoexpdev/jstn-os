#pragma once
#include "Wire.h"
#define TCA8418_REG_GPIO_INT_STAT_1 0x11
#define TCA8418_REG_GPIO_INT_STAT_2 0x12
#define TCA8418_REG_GPIO_INT_STAT_3 0x13
#define TCA8418_REG_KP_GPIO_1 0x1d
#define TCA8418_REG_KP_GPIO_2 0x1e
#define TCA8418_REG_KP_GPIO_3 0x1f
#define TCA8418_REG_STAT_OVR_FLOW_INT 8
#define TCA8418_REG_STAT_GPI_INT 2
#define TCA8418_REG_CFG 0x01
#define TCA8418_REG_INT_STAT 0x02
#define TCA8418_REG_GPI_EM_1 0x20
#define TCA8418_REG_GPI_EM_2 0x21
#define TCA8418_REG_GPI_EM_3 0x22
#define TCA8418_REG_CFG_KE_IEN 0x01
#define TCA8418_REG_STAT_K_INT 0x01
// This fake records the driver's calls at the pinned library API boundary, not I2C.
class Adafruit_TCA8418 {
 public:
  bool begin(uint8_t address, TwoWire* wire) {
    assert(wire == &Wire); keypadfixture::log("begin",address); return keypadfixture::beginOk;
  }
  bool matrix(uint8_t rows, uint8_t columns) {
    keypadfixture::log("matrix",rows,columns); return keypadfixture::matrixOk;
  }
  void disableInterrupts() { keypadfixture::log("disable"); keypadfixture::config &= ~3; }
  void writeRegister(uint8_t reg, uint8_t value) {
    keypadfixture::log("write",reg,value);
    if (reg==TCA8418_REG_CFG) keypadfixture::config=value;
    if (reg==TCA8418_REG_INT_STAT) keypadfixture::status &= ~value;
    if (reg==TCA8418_REG_INT_STAT && keypadfixture::arriveOnAck) {
      keypadfixture::fifo.push_back(keypadfixture::arriveOnAck); keypadfixture::arriveOnAck=0;
    }
  }
  uint8_t readRegister(uint8_t reg) {
    keypadfixture::log("register",reg);
    if (reg==TCA8418_REG_KP_GPIO_1) return keypadfixture::rowsMask;
    if (reg==TCA8418_REG_KP_GPIO_2) return 0xff;
    if (reg==TCA8418_REG_KP_GPIO_3) return 3;
    if (reg==TCA8418_REG_INT_STAT) return keypadfixture::status;
    return keypadfixture::config;
  }
  uint8_t available() { keypadfixture::log("available",keypadfixture::fifo.size()); return keypadfixture::fifo.size(); }
  uint8_t getEvent() {
    assert(!keypadfixture::fifo.empty());const auto raw=keypadfixture::fifo.front();
    if (!keypadfixture::stuck) keypadfixture::fifo.pop_front();
    keypadfixture::log("event",raw);return raw;
  }
};
