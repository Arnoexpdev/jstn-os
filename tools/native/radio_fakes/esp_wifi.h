#pragma once
using esp_err_t = int;
enum { ESP_OK = 0, ESP_ERR_WIFI_NOT_INIT = 1 };
enum wifi_mode_t { WIFI_MODE_NULL, WIFI_MODE_STA };
extern int modeResult;
extern wifi_mode_t sdkMode;
inline int esp_wifi_get_mode(wifi_mode_t* out) { *out = sdkMode; return modeResult; }
