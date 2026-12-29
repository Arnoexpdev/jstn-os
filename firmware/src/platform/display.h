#pragma once

#include <GxEPD2_BW.h>

namespace display {
using Canvas = GxEPD2_BW<GxEPD2_310_GDEQ031T10, GxEPD2_310_GDEQ031T10::HEIGHT>;

void setup();
Canvas& beginFrame(bool& full, int16_t partialHeight);
void powerOff();
struct FrameStatus {
  bool timedOut;
  bool busySeen;
  uint32_t maxBusyUs;
};
FrameStatus finishFrame();
void showBenchPattern(unsigned frame, const char* input = "");
void showBenchInput(unsigned frame, const char* input);
}
