#pragma once
enum { ESP_BT_CONTROLLER_STATUS_IDLE, ESP_BT_CONTROLLER_STATUS_INITED,
       ESP_BT_CONTROLLER_STATUS_ENABLED, ESP_BT_MODE_BLE };
struct esp_bt_controller_config_t {};
#define BT_CONTROLLER_INIT_CONFIG_DEFAULT() {}
extern int btStatus, failStep;
inline int esp_bt_controller_get_status() { return btStatus; }
inline int advanceBt(int step, int target) {
  if (failStep == step) return -1;
  btStatus = target;
  return 0;
}
inline int esp_bt_controller_init(esp_bt_controller_config_t*) {
  return advanceBt(1,ESP_BT_CONTROLLER_STATUS_INITED);
}
inline int esp_bt_controller_enable(int mode) {
  return mode == ESP_BT_MODE_BLE ? advanceBt(2,ESP_BT_CONTROLLER_STATUS_ENABLED) : -1;
}
inline int esp_bt_controller_disable() { return advanceBt(3,ESP_BT_CONTROLLER_STATUS_INITED); }
inline int esp_bt_controller_deinit() { return advanceBt(4,ESP_BT_CONTROLLER_STATUS_IDLE); }
