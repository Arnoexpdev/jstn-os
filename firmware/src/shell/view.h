#pragma once

#include "shell.h"

namespace shell {
bool render(const State& state, bool full, bool statusOnly, PowerAction terminal);
}
