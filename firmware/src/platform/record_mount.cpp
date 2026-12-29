#include "record_mount.h"

#if defined(ATLAS_LITTLEFS_PRODUCTION)
#include <Arduino.h>
#include "console.h"
#include <esp_littlefs.h>
#include <esp_partition.h>

namespace record_mount {
bool mount() {
  constexpr uint32_t expectedAddress = 0x00c10000;
  constexpr uint32_t expectedSize = 0x00080000;
  const auto* partition = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "atlasdata");
  if (partition == nullptr) {
    atlasConsole().println("sms storage unavailable: atlasdata partition layout mismatch");
    return false;
  }
  if (partition->address != expectedAddress || partition->size != expectedSize) {
    atlasConsole().printf("sms storage unavailable: atlasdata layout address=%lu size=%lu\n",
                  static_cast<unsigned long>(partition->address),
                  static_cast<unsigned long>(partition->size));
    return false;
  }

  bool blank = true;
  uint8_t bytes[1024];
  for (size_t offset = 0; offset < partition->size; offset += sizeof(bytes)) {
    const auto read = esp_partition_read(partition, offset, bytes, sizeof(bytes));
    if (read != ESP_OK) {
      atlasConsole().printf("sms storage unavailable: atlasdata blank check failed (%d)\n",
                    static_cast<int>(read));
      return false;
    }
    for (const auto byte : bytes) {
      if (byte != 0xff) {
        blank = false;
        break;
      }
    }
    if (!blank) break;
  }

  if (blank) {
    atlasConsole().println("atlasdata is erased; formatting first-use LittleFS");
    const auto formatted = esp_littlefs_format_partition(partition);
    if (formatted != ESP_OK) {
      atlasConsole().printf("sms storage unavailable: first-use format failed (%d)\n",
                    static_cast<int>(formatted));
      return false;
    }
  }

  esp_vfs_littlefs_conf_t config{};
  config.base_path = "/atlasdata";
  config.partition_label = "atlasdata";
  config.format_if_mount_failed = false;
  const auto mounted = esp_vfs_littlefs_register(&config);
  if (mounted != ESP_OK) {
    atlasConsole().printf("sms storage unavailable: LittleFS mount failed (%d); media left unchanged\n",
                  static_cast<int>(mounted));
    return false;
  }

  return true;
}
}
#endif
