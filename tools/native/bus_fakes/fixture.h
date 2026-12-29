#pragma once
#include <cassert>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <vector>
namespace busfixture {
extern std::vector<std::string> trace;
extern std::deque<int> i2cBytes, requests, endCodes;
extern std::map<int,int> levels;
extern unsigned thread, timeUs, transfers, replyAt;
extern bool locked, beginOk, sdkOk, rawOk;
extern uint8_t driveResult;
extern void (*busyCallback)(const void*);
inline void log(const char* label, unsigned a=0, unsigned b=0, unsigned c=0, unsigned d=0) {
  trace.push_back("t"+std::to_string(thread)+" "+label+" "+std::to_string(a)+" "+std::to_string(b)+" "+std::to_string(c)+" "+std::to_string(d));
}
}
