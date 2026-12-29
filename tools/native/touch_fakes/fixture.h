#pragma once
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
namespace touchfixture {
struct Response { size_t returned; std::vector<int> bytes; };
extern std::deque<Response> replies;
extern std::deque<int> endCodes, reading;
extern std::vector<std::string> trace;
extern bool lineHigh, interruptOnPin, interruptOnRequest;
extern size_t written;
extern void (*handler)();
inline void log(const char* name, unsigned a=0, unsigned b=0) {
  trace.push_back(std::string(name)+" "+std::to_string(a)+" "+std::to_string(b));
}
}
