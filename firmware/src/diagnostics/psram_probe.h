#pragma once

#include <cstddef>
namespace diagnostics {

// Runs one bounded RAM probe and sends its results in task context.
void reportPsramProbe(bool (*write)(const char*, size_t));

}
