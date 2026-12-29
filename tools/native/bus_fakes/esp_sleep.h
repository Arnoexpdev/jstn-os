#pragma once
#include "driver/gpio.h"
using esp_err_t=int;
constexpr int ESP_ERR_SLEEP_TOO_SHORT_SLEEP_DURATION=2,ESP_ERR_SLEEP_REJECT=1,ESP_SLEEP_WAKEUP_UNDEFINED=0,ESP_SLEEP_WAKEUP_TIMER=1,ESP_SLEEP_WAKEUP_GPIO=2;
namespace busfixture {
extern bool timerArmed, gpioArmed;
extern unsigned attempts;
}
inline int esp_sleep_enable_gpio_wakeup() { busfixture::gpioArmed=true; return ESP_OK; }
inline int esp_sleep_enable_timer_wakeup(uint64_t us) {
  assert(us==500000); busfixture::timerArmed=true; return ESP_OK;
}
inline void esp_sleep_disable_wakeup_source(int source) {
  if (source==ESP_SLEEP_WAKEUP_TIMER) busfixture::timerArmed=false;
  else if (source==ESP_SLEEP_WAKEUP_GPIO) busfixture::gpioArmed=false;
  else assert(false);
}
inline int esp_light_sleep_start() {
  using namespace busfixture;
  assert(timerArmed && attempts<5);
  if (++attempts==1) return ESP_ERR_SLEEP_TOO_SHORT_SLEEP_DURATION;
  return gpioArmed ? ESP_ERR_SLEEP_REJECT : ESP_OK;
}
inline int esp_sleep_get_wakeup_cause() { return ESP_SLEEP_WAKEUP_TIMER; }
