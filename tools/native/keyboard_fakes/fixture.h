#pragma once
#include <cassert>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
namespace keypadfixture {
extern std::deque<uint8_t> fifo;
extern std::vector<std::string> trace;
extern bool beginOk, matrixOk, irqLow;
extern uint8_t config, arriveOnAck, rowsMask, status;
extern bool stuck;
extern uint32_t now;
inline void log(const char* label, unsigned a=0, unsigned b=0) {
  trace.push_back(std::string(label)+" "+std::to_string(a)+" "+std::to_string(b));
}
}
