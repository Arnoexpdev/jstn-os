#pragma once

#include "../os/hal/touch.h"

namespace touch {
bool setup();
bool read(Point& point, bool& active);
}
