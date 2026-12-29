#pragma once

#include "../power/gauge.h"
#include "../power/suspend.h"

namespace power_board {
using power::SleepResult;
using power::SleepActivity;
using power::SleepReport;
using power::ShutdownResult;

power::Battery readBattery();
SleepReport sleepUntilKey(SleepActivity (*serviceCellular)() = nullptr);
ShutdownResult shutdown();
}
