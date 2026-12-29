#pragma once

#include <cstring>

#include "shell.h"

namespace shell {
constexpr uint32_t terminalFrameDeadlineUs = 60000000;

enum class FrameResult { complete, busyTimeout, busyMissing, deadline };

struct FrameRequest {
  DisplayedSms displayed;
  uint32_t callEpoch = 0;
  uint32_t id = 0;
  uint32_t submittedUs = 0;
  uint32_t inputUs = 0;
  bool hasInput = false;
  bool full = false;
  bool statusOnly = false;
  PowerAction terminal = PowerAction::none;
};

inline void acknowledgeCallControls(State& state, const FrameRequest& frame, FrameResult result) {
  if (result == FrameResult::complete && !frame.statusOnly && frame.terminal == PowerAction::none)
    state.phone.presented(frame.callEpoch);
}

struct FrameSnapshot {
  FrameRequest request;
  State state;
  messages::History history;
  char powerMessage[64];
  char contactMessage[64];
  char timeMessage[64];
  char composeFeedback[64];

  FrameSnapshot() = default;
  FrameSnapshot(const FrameSnapshot&) = delete;
  FrameSnapshot& operator=(const FrameSnapshot&) = delete;

  void capture(const State& source, FrameRequest frame) {
    request = frame;
    request.callEpoch = source.phone.controlsEpoch();
    // Message and Phone feedback are static literals (or null) at every writer.
    // Other feedback may refer to temporary storage and is owned by this snapshot.
    state = source;
    state.internet.passwordKey = 0;
    if (frame.statusOnly || frame.terminal != PowerAction::none || source.phone.controlsCall())
      state.internet.password.hide();
    if (source.history) {
      history = *source.history;
      state.history = &history;
    }
    state.powerMessage = copyText(powerMessage, source.powerMessage);
    state.contactMessage = copyText(contactMessage, source.contactMessage);
    state.timeMessage = copyText(timeMessage, source.timeMessage);
    state.compose.feedback = copyText(composeFeedback, source.compose.feedback);
  }

 private:
  static const char* copyText(char (&buffer)[64], const char* text) {
    if (!text) return nullptr;
    std::strncpy(buffer, text, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    return buffer;
  }
};

// Access is serialized by the worker's mailbox mutex.
class RenderQueue {
 public:
  uint32_t submit(const State& state, FrameRequest frame) {
    if (pendingFlag_ && pending_.request.terminal != PowerAction::none) return 0;
    frame.id = ++generation_;
    if (!frame.id) frame.id = ++generation_;
    if (pendingFlag_) {
      const auto& previous = pending_.request;
      frame.full = frame.full || previous.full;
      frame.statusOnly = frame.statusOnly && previous.statusOnly;
      if (previous.hasInput) {
        frame.hasInput = true;
        frame.inputUs = previous.inputUs;
      }
    }
    pending_.capture(state, frame);
    pendingFlag_ = true;
    return frame.id;
  }

  void cancel(uint32_t id) {
    if (pendingFlag_ && pending_.request.id == id) {
      pending_.state.internet.password.hide();
      pendingFlag_ = false;
    }
  }

  bool take(FrameSnapshot& active) {
    if (!pendingFlag_) return false;
    active.capture(pending_.state, pending_.request);
    pending_.state.internet.password.hide();
    pendingFlag_ = false;
    return true;
  }

 private:
  FrameSnapshot pending_;
  uint32_t generation_ = 0;
  bool pendingFlag_ = false;
};

inline bool terminalExpired(uint32_t submittedUs, uint32_t nowUs) {
  return nowUs - submittedUs >= terminalFrameDeadlineUs;
}

inline bool terminalSucceeded(uint32_t expectedId, FrameRequest frame,
                              FrameResult result, uint32_t finishedUs) {
  return expectedId != 0 && frame.id == expectedId && frame.terminal != PowerAction::none &&
         result == FrameResult::complete && !terminalExpired(frame.submittedUs, finishedUs);
}
}
