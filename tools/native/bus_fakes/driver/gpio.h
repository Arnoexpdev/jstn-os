#pragma once
#include "Arduino.h"
using gpio_num_t=int;
constexpr int ESP_OK=0,GPIO_INTR_LOW_LEVEL=0;
inline int gpio_wakeup_enable(int,int) { return 0; }
inline void gpio_wakeup_disable(int) {}
