#ifdef ATLAS_PSRAM_PROBE

#include "psram_probe.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <soc/soc_memory_types.h>
#ifdef BOARD_HAS_PSRAM
#include <esp32s3/spiram.h>
#endif

#include <cstdio>
#include <initializer_list>

namespace {

constexpr size_t kProbeBytes = 64 * 1024;
constexpr uint32_t kInternal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr uint32_t kExternal = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr uint32_t kDma = kInternal | MALLOC_CAP_DMA;

struct Result {
  const char* location = "none";
  bool verified = false;
  bool dma = false;
  uint32_t elapsedUs = 0;
};

Result exercise(uint32_t caps, bool tryExternal, bool tryInternal) {
  auto* buffer = tryExternal ? heap_caps_malloc(kProbeBytes, kExternal) : nullptr;
  if (!buffer && tryInternal) buffer = heap_caps_malloc(kProbeBytes, caps);
  if (!buffer) return {};

  Result result;
  result.location = esp_ptr_external_ram(buffer) ? "external" : "internal";
  result.dma = esp_ptr_dma_capable(buffer);
  auto* words = static_cast<volatile uint32_t*>(buffer);
  constexpr size_t kWords = kProbeBytes / sizeof(*words);
  result.verified = true;
  const auto startedUs = esp_timer_get_time();
  for (const uint32_t seed : {0x5aa55aa5U, 0xa55aa55aU}) {
    for (size_t i = 0; i < kWords; ++i) words[i] = seed ^ static_cast<uint32_t>(i);
    for (size_t i = 0; i < kWords; ++i) {
      if (words[i] != (seed ^ static_cast<uint32_t>(i))) result.verified = false;
    }
  }
  result.elapsedUs = static_cast<uint32_t>(esp_timer_get_time() - startedUs);
  heap_caps_free(buffer);
  return result;
}

struct Probe {
  size_t externalTotal = heap_caps_get_total_size(kExternal);
  size_t externalFree = heap_caps_get_free_size(kExternal);
  size_t internalFree = heap_caps_get_free_size(kInternal);
  size_t internalLargest = heap_caps_get_largest_free_block(kInternal);

  const Result results[4] = {
      exercise(kInternal, externalTotal != 0, true),
      exercise(kInternal, false, true),
      exercise(kInternal, false, false),
      exercise(kDma, false, true),
  };
};

}  // namespace

namespace diagnostics {

void reportPsramProbe(bool (*write)(const char*, size_t)) {
  static unsigned lineNumber = 0;
  static uint32_t lastAttemptMs = 0;
  if (lineNumber >= 5 || millis() - lastAttemptMs < 100) return;
  lastAttemptMs = millis();
  static const Probe probe;

  char line[192];
  int length;
  if (lineNumber == 0) {
#ifdef BOARD_HAS_PSRAM
#if CONFIG_SPIRAM_MODE_OCT
    constexpr char mode[] = "opi";
#else
    constexpr char mode[] = "qspi";
#endif
    const bool initialized = esp_spiram_is_initialized();
    const auto physicalBytes = initialized ? esp_spiram_get_size() : 0;
#else
    constexpr char mode[] = "disabled";
    constexpr bool initialized = false;
    constexpr size_t physicalBytes = 0;
#endif
    length = std::snprintf(line, sizeof(line),
        "PSRAM_CONFIG mode=%s arduino_found=%d sdk_initialized=%d physical_bytes=%u"
        " ext_total=%u ext_free=%u internal_free=%u internal_largest=%u\n",
        mode, psramFound(), initialized, static_cast<unsigned>(physicalBytes),
        static_cast<unsigned>(probe.externalTotal),
        static_cast<unsigned>(probe.externalFree),
        static_cast<unsigned>(probe.internalFree),
        static_cast<unsigned>(probe.internalLargest));
  } else {
    constexpr const char* names[] = {"preferred", "external_failure", "both_fail", "dma"};
    const auto& result = probe.results[lineNumber - 1];
    length = std::snprintf(line, sizeof(line),
        "PSRAM_TEST case=%s bytes=%u location=%s verified=%d dma=%d us=%u\n",
        names[lineNumber - 1], static_cast<unsigned>(kProbeBytes),
        result.location, result.verified, result.dma, static_cast<unsigned>(result.elapsedUs));
  }
  if (length > 0 && static_cast<size_t>(length) < sizeof(line) &&
      write(line, static_cast<size_t>(length))) ++lineNumber;
}

}  // namespace diagnostics

#endif
