#include "../src/platform/nvs_store.h"

#include <nvs.h>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
constexpr char kFixtureKey[] = "bench_fixture";
bool namespaceExists = false;
bool open = false;
esp_err_t writeError = ESP_OK;
esp_err_t commitError = ESP_OK;
esp_err_t statsError = ESP_OK;
esp_err_t openError = ESP_OK;
esp_err_t readError = ESP_OK;
std::vector<uint8_t> saved;
std::vector<uint8_t> pending;
}

esp_err_t nvs_get_stats(const char* part_name, nvs_stats_t* stats) {
  assert(part_name == nullptr && !open);
  *stats = {24, 606, 630, 2};
  return statsError;
}

esp_err_t nvs_open(const char* name, nvs_open_mode_t mode, nvs_handle_t* handle) {
  assert(std::strcmp(name, "atlas001") == 0 && !open);
  if (openError != ESP_OK) return openError;
  if (mode == NVS_READONLY && !namespaceExists) {
    return ESP_ERR_NVS_NOT_FOUND;
  }
  namespaceExists = true;
  open = true;
  *handle = 1;
  return ESP_OK;
}

esp_err_t nvs_get_blob(nvs_handle_t handle, const char* key, void* data, size_t* size) {
  assert(open && handle == 1 && std::strcmp(key, kFixtureKey) == 0);
  if (readError != ESP_OK) return readError;
  if (saved.empty()) {
    return ESP_ERR_NVS_NOT_FOUND;
  }
  if (*size < saved.size()) {
    *size = saved.size();
    return ESP_ERR_NVS_INVALID_LENGTH;
  }
  std::memcpy(data, saved.data(), saved.size());
  *size = saved.size();
  return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t handle, const char* key, const void* data, size_t size) {
  assert(open && handle == 1 && std::strcmp(key, kFixtureKey) == 0);
  if (writeError == ESP_OK) {
    const auto* bytes = static_cast<const uint8_t*>(data);
    pending.assign(bytes, bytes + size);
  }
  return writeError;
}

esp_err_t nvs_commit(nvs_handle_t handle) {
  assert(open && handle == 1 && !pending.empty());
  if (commitError == ESP_OK) {
    saved = pending;
  }
  return commitError;
}

void nvs_close(nvs_handle_t handle) {
  assert(open && handle == 1);
  open = false;
  pending.clear();
}

int main() {
  uint8_t bytes[4]{};
  constexpr uint8_t fixture[] = {0xa7, 0x01, 0x15, 0x5a};
  constexpr uint8_t newValue[] = {1, 2};
  size_t size = sizeof(bytes);

  const auto capacity = storage::capacity();
  assert(capacity.freeEntries == 606 && capacity.totalEntries == 630);
  statsError = ESP_FAIL;
  const auto unavailable = storage::capacity();
  assert(unavailable.freeEntries == 0 && unavailable.totalEntries == 0 && !namespaceExists);

  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::missing);
  writeError = ESP_ERR_NVS_NOT_ENOUGH_SPACE;
  assert(!storage::write(kFixtureKey, fixture, sizeof(fixture)) && !open);
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::missing);

  writeError = ESP_OK;
  assert(storage::write(kFixtureKey, fixture, sizeof(fixture)) && !open);
  commitError = ESP_FAIL;
  assert(!storage::write(kFixtureKey, newValue, sizeof(newValue)) && !open);
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::ok && !open);
  assert(size == sizeof(fixture) && std::memcmp(bytes, fixture, size) == 0);

  size = 1;
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::error);
  assert(size == 1 && !open);
  assert(storage::read(kFixtureKey, nullptr, size) == storage::ReadResult::error);
  assert(storage::read(nullptr, bytes, size) == storage::ReadResult::error);
  assert(!storage::write(nullptr, bytes, sizeof(bytes)));
  assert(!storage::write(kFixtureKey, nullptr, sizeof(bytes)));
  assert(!storage::write(kFixtureKey, bytes, 0));
  size = 0;
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::error && !open);
  size = sizeof(bytes);
  openError = ESP_FAIL;
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::error);
  assert(size == sizeof(bytes) && !open);
  assert(!storage::write(kFixtureKey, newValue, sizeof(newValue)) && !open);
  openError = ESP_ERR_NVS_NOT_FOUND;
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::missing && !open);
  openError = ESP_OK;
  readError = ESP_FAIL;
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::error);
  assert(size == sizeof(bytes) && !open);
  readError = ESP_OK;
  assert(storage::read(kFixtureKey, bytes, size) == storage::ReadResult::ok);
  assert(size == sizeof(fixture) && std::memcmp(bytes, fixture, size) == 0);
}
