#pragma once

#include "render_queue.h"

namespace shell {
struct FrameCompletion {
  FrameRequest request;
  FrameResult result;
  Page page;
  size_t selection;
  uint32_t startedUs;
  uint32_t finishedUs;
  uint32_t busyUs;
  uint32_t stackMinimum;
  bool full;
};

bool startRenderer();
uint32_t submitFrame(const State& state, FrameRequest request);
void cancelPendingFrame(uint32_t id);
bool takeFrameCompletion(FrameCompletion& completion);
}
