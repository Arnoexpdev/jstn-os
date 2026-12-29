#pragma once

#include <stddef.h>

using esp_err_t = int;
using nvs_handle_t = unsigned;

enum nvs_open_mode_t { NVS_READONLY, NVS_READWRITE };
constexpr esp_err_t ESP_OK = 0;
constexpr esp_err_t ESP_ERR_NVS_NOT_FOUND = 1;
constexpr esp_err_t ESP_ERR_NVS_INVALID_LENGTH = 2;
constexpr esp_err_t ESP_ERR_NVS_NOT_ENOUGH_SPACE = 3;
constexpr esp_err_t ESP_FAIL = -1;

struct nvs_stats_t {
  size_t used_entries;
  size_t free_entries;
  size_t total_entries;
  size_t namespace_count;
};

esp_err_t nvs_open(const char* name, nvs_open_mode_t mode, nvs_handle_t* handle);
esp_err_t nvs_get_stats(const char* part_name, nvs_stats_t* stats);
esp_err_t nvs_get_blob(nvs_handle_t handle, const char* key, void* data, size_t* size);
esp_err_t nvs_set_blob(nvs_handle_t handle, const char* key, const void* data, size_t size);
esp_err_t nvs_commit(nvs_handle_t handle);
void nvs_close(nvs_handle_t handle);
