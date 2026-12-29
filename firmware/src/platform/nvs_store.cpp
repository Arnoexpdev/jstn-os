#include "nvs_store.h"

#include <nvs.h>

namespace {
constexpr char kNamespace[] = "atlas001";

storage::ReadResult readResult(esp_err_t error) {
  if (error == ESP_OK) {
    return storage::ReadResult::ok;
  }
  return error == ESP_ERR_NVS_NOT_FOUND ? storage::ReadResult::missing
                                        : storage::ReadResult::error;
}
}

namespace storage {

ReadResult read(const char* key, void* data, size_t& size) {
  if (key == nullptr || data == nullptr || size == 0) {
    return ReadResult::error;
  }
  nvs_handle_t handle;
  const esp_err_t opened = nvs_open(kNamespace, NVS_READONLY, &handle);
  if (opened != ESP_OK) {
    return readResult(opened);
  }

  size_t actual = size;
  const esp_err_t result = nvs_get_blob(handle, key, data, &actual);
  nvs_close(handle);
  if (result == ESP_OK) {
    size = actual;
  }
  return readResult(result);
}

bool write(const char* key, const void* data, size_t size) {
  if (key == nullptr || data == nullptr || size == 0) {
    return false;
  }
  nvs_handle_t handle;
  if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK) {
    return false;
  }

  const bool saved = nvs_set_blob(handle, key, data, size) == ESP_OK &&
                     nvs_commit(handle) == ESP_OK;
  nvs_close(handle);
  return saved;
}

Capacity capacity() {
  nvs_stats_t stats{};
  Capacity result;
  if (nvs_get_stats(nullptr, &stats) == ESP_OK) {
    result.freeEntries = stats.free_entries;
    result.totalEntries = stats.total_entries;
  }
  return result;
}

}
