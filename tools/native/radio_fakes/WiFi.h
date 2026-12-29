#pragma once
#include "esp_wifi.h"
struct WifiFixture {
  bool persist = true, automatic = true, accepted = true, change = true;
  wifi_mode_t current = WIFI_MODE_NULL;
  void persistent(bool enabled) { persist = enabled; }
  void setAutoReconnect(bool enabled) { automatic = enabled; }
  wifi_mode_t getMode() const { return current; }
  bool mode(wifi_mode_t requested) {
    if (change) current = requested;
    return accepted;
  }
};
extern WifiFixture WiFi;
