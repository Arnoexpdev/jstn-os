#pragma once

#include "../os/hal/keyboard.h"

namespace keyboard {
bool setup();
// Called by the single loop owner, including between light-sleep intervals.
enum class Health { ready, recovered, unavailable };
Health maintain(uint32_t now);
bool read(Event& event);
bool armWake(bool requireSequence = false);
bool takeWakePress();
void disarmWake();
}
