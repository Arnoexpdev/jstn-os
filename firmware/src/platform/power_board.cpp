#include "power_board.h"

#include <Arduino.h>
#include "i2c_bus.h"
#include <driver/gpio.h>
#include <esp_sleep.h>

#include "board.h"
#include "keyboard.h"

namespace {
power::Gauge<TwoWire> gauge() {
  return {board_bus::i2c(), board::I2cConfig::fuelGaugeAddress, board::I2cConfig::chargerAddress};
}
constexpr gpio_num_t kKeyWake = static_cast<gpio_num_t>(board::keyboardInterrupt);

}

namespace power_board {
power::Battery readBattery() { return gauge().sample(); }

namespace {
struct EspSleep {
  bool pinEnabled{}, riEnabled{}, rxEnabled{}, wakeEnabled{}, timerEnabled{};
  const gpio_num_t ri = static_cast<gpio_num_t>(board::cellularRi);
  const gpio_num_t rx = static_cast<gpio_num_t>(board::cellularUartRx);

  bool arm(bool serviceEnabled) {
    pinEnabled = keyboard::armWake(true) &&
                 gpio_wakeup_enable(kKeyWake, GPIO_INTR_LOW_LEVEL) == ESP_OK;
#ifdef ATLAS_KEYBOARD_ONLY_WAKE
    (void)serviceEnabled;
    const bool modemGpioWake = false;
#else
    const bool modemGpioWake = serviceEnabled;
#endif
    riEnabled = modemGpioWake && gpio_wakeup_enable(ri, GPIO_INTR_LOW_LEVEL) == ESP_OK;
    rxEnabled = modemGpioWake && gpio_wakeup_enable(rx, GPIO_INTR_LOW_LEVEL) == ESP_OK;
    wakeEnabled = (pinEnabled || riEnabled || rxEnabled) &&
                  esp_sleep_enable_gpio_wakeup() == ESP_OK;
    // A periodic check also sees the keypad FIFO if the interrupt line
    // does not wake this board revision. Timer wakes keep the shell asleep.
    timerEnabled = esp_sleep_enable_timer_wakeup(500000) == ESP_OK;
    return timerEnabled;
  }
  unsigned lowSamples = 0;

  bool keypadAvailable() {
    const auto health = keyboard::maintain(millis());
    if (health == keyboard::Health::unavailable) return false;
    if (health == keyboard::Health::recovered) keyboard::armWake(true);
    return true;
  }
  bool keyPressed() const { return keyboard::takeWakePress(); }
  void wait(unsigned ms) const { delay(ms); }
  int sleep() {
    // A level IRQ still low after FIFO ACK can continuously wake or reject
    // sleep. Keep polling the same keys on the half-second timer.
    if (pinEnabled) {
      lowSamples = digitalRead(board::keyboardInterrupt) == LOW ? lowSamples + 1 : 0;
      if (lowSamples >= 3) {
        gpio_wakeup_disable(kKeyWake);
        pinEnabled = false;
        if (wakeEnabled && !riEnabled && !rxEnabled) {
          esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
          wakeEnabled = false;
        }
      }
    }
    return esp_light_sleep_start();
  }
  bool completed(int status) const { return status == ESP_OK; }
  bool rejected(int status) const {
    return status == ESP_ERR_SLEEP_REJECT || status == ESP_ERR_SLEEP_TOO_SHORT_SLEEP_DURATION;
  }
  int cause(int status) const {
    return completed(status) ? esp_sleep_get_wakeup_cause() : ESP_SLEEP_WAKEUP_UNDEFINED;
  }
  bool usbRecovery() const {
#ifdef ATLAS_KEYBOARD_ONLY_WAKE
    return false;
#else
    return readBattery().supply == power::Supply::external;
#endif
  }
  void disarm() {
    if (timerEnabled) esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    if (riEnabled) gpio_wakeup_disable(ri);
    if (rxEnabled) gpio_wakeup_disable(rx);

    if (wakeEnabled) {
      esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    }
    if (pinEnabled) {
      gpio_wakeup_disable(kKeyWake);
    }
    keyboard::disarmWake();
  }
};
}

SleepReport sleepUntilKey(power::StandbyService service) {
  EspSleep adapter;
  return power::suspend(adapter, service);
}

ShutdownResult shutdown() {
  return gauge().shutdown([](unsigned ms) { delay(ms); });
}
}
