#pragma once

namespace radio {
enum class State { unavailable, off, on };

struct ToggleResult {
  bool applied;
  State state;
};

ToggleResult set(bool enabled, bool (*apply)(bool), State (*observe)());
const char* label(State state);
}
