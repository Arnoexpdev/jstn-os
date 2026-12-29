#include "radio_board.h"
#include "../radio/adapter.h"

#include <WiFi.h>
#include <esp_bt.h>
#include <esp_wifi.h>

namespace {
bool applyWifi(bool enabled) {
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  return WiFi.mode(enabled ? WIFI_MODE_STA : WIFI_MODE_NULL);
}

bool applyBluetooth(bool enabled) {
  const auto state = esp_bt_controller_get_status();
  if (enabled) {
    if (state == ESP_BT_CONTROLLER_STATUS_ENABLED) {
      return true;
    }
    if (state == ESP_BT_CONTROLLER_STATUS_IDLE) {
      esp_bt_controller_config_t config = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
      if (esp_bt_controller_init(&config) != ESP_OK) {
        return false;
      }
    }
    return esp_bt_controller_enable(ESP_BT_MODE_BLE) == ESP_OK;
  }

  if (state == ESP_BT_CONTROLLER_STATUS_IDLE) {
    return true;
  }
  if (state == ESP_BT_CONTROLLER_STATUS_ENABLED && esp_bt_controller_disable() != ESP_OK) {
    return false;
  }
  return esp_bt_controller_deinit() == ESP_OK;
}
}

namespace radio_board {

radio::State wifiState() {
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    return radio::State::on;
  }
  wifi_mode_t configured;
  const esp_err_t read = esp_wifi_get_mode(&configured);
  if (read == ESP_ERR_WIFI_NOT_INIT || (read == ESP_OK && configured == WIFI_MODE_NULL)) {
    return radio::State::off;
  }
  return radio::State::unavailable;
}

radio::State bluetoothState() {
  return esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_ENABLED
             ? radio::State::on : radio::State::off;
}

namespace {
constexpr radio::Adapter wifi{applyWifi, wifiState};
constexpr radio::Adapter bluetooth{applyBluetooth, bluetoothState};
}

radio::ToggleResult setWifi(bool enabled) {
  return wifi.change(enabled);
}

radio::ToggleResult setBluetooth(bool enabled) {
  return bluetooth.change(enabled);
}

bool turnOff() {
  return radio::turnOff(wifi, bluetooth);
}
}
