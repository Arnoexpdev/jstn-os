#include "crash_store.h"

#ifdef ESP_PLATFORM

#include <cstring>

#include <esp_core_dump.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

namespace diagnostics {

CrashReport inspectCrash() {
  CrashReport report;
  report.state = CrashRecovery::inaccessible;

  const auto* partition = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_COREDUMP, nullptr);
  if (!partition) return report;

  uint32_t bytes = 0;
  if (esp_partition_read(partition, 0, &bytes, sizeof(bytes)) != ESP_OK) return report;
  if (bytes == UINT32_MAX) {
    report.state = CrashRecovery::absent;
    return report;
  }
  // The SDK uses the same error for a blank header and an invalid length.
  // Check the length word before asking the SDK to scan the partition.
  if (bytes <= 2 * sizeof(uint32_t) || bytes > partition->size) {
    report.state = CrashRecovery::corrupt;
    return report;
  }
  report.dumpBytes = bytes;

  const auto checked = esp_core_dump_image_check();
  if (checked != ESP_OK) {
    if (checked == ESP_ERR_INVALID_CRC || checked == ESP_ERR_INVALID_SIZE) {
      report.state = CrashRecovery::corrupt;
    }
    return report;
  }

  esp_core_dump_summary_t summary{};
  if (esp_core_dump_get_summary(&summary) != ESP_OK) {
    report.state = CrashRecovery::corrupt;
    return report;
  }
  report.state = CrashRecovery::valid;

  // Copy only the SDK's fixed ELF hash prefix. Formatting checks that it
  // contains only hex before anything from flash reaches the serial port.
  static_assert(sizeof(report.elfSha256) == sizeof(summary.app_elf_sha256),
                "Crash report identity must match the pinned SDK");
  std::memcpy(report.elfSha256, summary.app_elf_sha256, sizeof(report.elfSha256));

  char running[sizeof(report.elfSha256)]{};
  report.runningElfKnown = esp_ota_get_app_elf_sha256(running, sizeof(running)) ==
                           sizeof(running) && running[sizeof(running) - 1] == '\0';
  report.elfMatchesRunningBuild =
      report.runningElfKnown && std::memcmp(running, report.elfSha256, sizeof(running)) == 0;
  return report;
}

}  // namespace diagnostics

#endif  // ESP_PLATFORM
