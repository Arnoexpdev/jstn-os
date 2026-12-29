#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <ff.h>
#include <diskio.h>
#include <sd_diskio.h>
#include <esp_heap_caps.h>
#include <esp_partition.h>

#include "platform/board.h"
#include "boards/t-deck-pro/buses.h"
#include "platform/storage_probe.h"
#ifdef ATLAS_SD_WRITE_FIXTURE
#include "platform/sd_fixture.h"
#endif
#include "shell/render_worker.h"

#if CONFIG_DISABLE_HAL_LOCKS
#error "The storage probe requires the Arduino SPI transaction lock"
#endif

// The probe reads raw flash and never opens NVS. Skip Arduino's NVS
// initialization, which can erase the partition on a version or space error.
extern "C" esp_err_t __wrap_nvs_flash_init() {
  return ESP_OK;
}

// Arduino ESP32 2.0.14's SD disk driver exposes this to FatFs. Initialize
// the card without mounting a filesystem.
DSTATUS ff_sd_initialize(uint8_t drive);

namespace {
constexpr uint8_t kNoDrive = 0xff;
constexpr uint32_t kCardHz = board::SpiConfig::cardClockHz;
constexpr uint32_t kInternalHeap = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
uint8_t drive = kNoDrive;
#ifdef ATLAS_SD_WRITE_FIXTURE
bool fatAttempted = false;
#endif
uint32_t sectors = 0;
uint32_t nextReadMs = 0;
uint32_t nextFrameMs = 0;
bool panelReady = false;
uint8_t buffer[512];
shell::State view;
storage_probe::ReadBurst burst;

void reportHeap() {
  Serial.printf("heap free=%u minimum=%u\n",
                static_cast<unsigned>(heap_caps_get_free_size(kInternalHeap)),
                static_cast<unsigned>(heap_caps_get_minimum_free_size(kInternalHeap)));
}

void reportPartitions() {
  auto partition = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, nullptr);
  while (partition) {
    const auto* entry = esp_partition_get(partition);
    Serial.printf("partition label=%s type=%u subtype=%u offset=0x%06lx bytes=%lu encrypted=%d\n",
                  entry->label, static_cast<unsigned>(entry->type),
                  static_cast<unsigned>(entry->subtype), static_cast<unsigned long>(entry->address),
                  static_cast<unsigned long>(entry->size), entry->encrypted);
    if (entry->type == ESP_PARTITION_TYPE_DATA &&
        (entry->subtype == ESP_PARTITION_SUBTYPE_DATA_NVS ||
         entry->subtype == ESP_PARTITION_SUBTYPE_DATA_SPIFFS)) {
      uint32_t programmed = 0;
      esp_err_t result = ESP_OK;
      for (uint32_t offset = 0; offset < entry->size; offset += sizeof(buffer)) {
        const size_t size = std::min<size_t>(sizeof(buffer), entry->size - offset);
        result = esp_partition_read_raw(entry, offset, buffer, size);
        if (result != ESP_OK) break;
        if (!storage_probe::erased(buffer, size)) ++programmed;
        if (offset % 65536 == 0) delay(1);
      }
      Serial.printf("flash_scan label=%s result=%s programmed_blocks=%lu block_bytes=%u\n",
                    entry->label, esp_err_to_name(result), static_cast<unsigned long>(programmed),
                    static_cast<unsigned>(sizeof(buffer)));
    }
    partition = esp_partition_next(partition);
  }
}

void releaseCard() {
  if (drive == kNoDrive) return;
  const uint32_t started = micros();
#ifdef ATLAS_SD_WRITE_FIXTURE
  if (fatAttempted) {
    sd_fixture::detach();
    sdcard_unmount(drive);
    fatAttempted = false;
  }
#endif
  {
    storage_probe::BusLease<SPIClass, SPISettings> lease(SPI, SPISettings(kCardHz, MSBFIRST, SPI_MODE0));
    sdcard_uninit(drive);
    digitalWrite(board::sdCs, HIGH);
  }
  drive = kNoDrive;
  sectors = 0;
  Serial.printf("sd release_us=%lu\n", micros() - started);
}

// CMD0 is the first SPI-mode handshake and does not access card data.
void inspectIdleResponse(uint32_t hz) {
  uint8_t response = 0xff;
  {
    storage_probe::BusLease<SPIClass, SPISettings> lease(SPI, SPISettings(hz, MSBFIRST, SPI_MODE0));
    digitalWrite(board::sdCs, HIGH);
    for (unsigned count = 0; count < 10; ++count) SPI.transfer(0xff);
    digitalWrite(board::sdCs, LOW);
    constexpr uint8_t command[] = {0x40, 0, 0, 0, 0, 0x95};
    for (const auto byte : command) SPI.transfer(byte);
    for (unsigned count = 0; count < 16 && (response & 0x80) != 0; ++count) {
      response = SPI.transfer(0xff);
    }
    digitalWrite(board::sdCs, HIGH);
    SPI.transfer(0xff);
  }
  Serial.printf("sd cmd0 clock_hz=%lu response=0x%02x\n",
                static_cast<unsigned long>(hz), static_cast<unsigned>(response));
}

void initCard() {
  releaseCard();
  const uint32_t started = micros();
  drive = sdcard_init(board::sdCs, &SPI, kCardHz);
  const bool ready = drive != kNoDrive && ff_sd_initialize(drive) == 0;
  sectors = ready ? sdcard_num_sectors(drive) : 0;
  Serial.printf("sd init=%s sectors=%lu read_clock_hz=%lu elapsed_us=%lu\n",
                sectors ? "ready" : "unavailable", static_cast<unsigned long>(sectors),
                static_cast<unsigned long>(kCardHz), micros() - started);
  if (!sectors) releaseCard();
  reportHeap();
}

void submitFrame(bool full) {
  shell::FrameRequest request;
  request.full = full;
  request.submittedUs = micros();
  view.selection = (view.selection + 1) % shell::homeRows;
  shell::submitFrame(view, request);
}

void readSector() {
  const uint32_t sector = burst.sector();
  const bool panelBusy = digitalRead(board::displayBusy) == LOW;
  const uint32_t started = micros();
  const bool ok = sd_read_raw(drive, buffer, sector);
  const uint32_t elapsed = micros() - started;
  burst.finishRead(ok);
  Serial.printf("sd sector=%lu result=%s elapsed_us=%lu panel_busy_start=%d panel_busy_end=%d\n",
                static_cast<unsigned long>(sector), ok ? "complete" : "read_failed",
                static_cast<unsigned long>(elapsed), panelBusy, digitalRead(board::displayBusy) == LOW);
  if (!ok) releaseCard();
  if (!burst.active()) reportHeap();
}
}

void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  pinMode(board::cellularEnable, OUTPUT);
  digitalWrite(board::cellularEnable, LOW);
  if (shell::startRenderer()) submitFrame(true);
  else Serial.println("panel worker unavailable");
}

void loop() {
  shell::FrameCompletion frame{};
  if (shell::takeFrameCompletion(frame)) {
    panelReady = true;
    Serial.printf("panel id=%lu result=%u full=%d frame_us=%lu busy_us=%lu stack_min=%lu\n",
                  static_cast<unsigned long>(frame.request.id), static_cast<unsigned>(frame.result),
                  frame.full, static_cast<unsigned long>(frame.finishedUs - frame.startedUs),
                  static_cast<unsigned long>(frame.busyUs), static_cast<unsigned long>(frame.stackMinimum));
  }
  if (Serial.available()) {
    const auto command = static_cast<char>(Serial.read());
    if (command == '?') {
#ifdef ATLAS_SD_WRITE_FIXTURE
      Serial.println("FAT fixture: i raw init, M mount, A copy, Z paced copy, P page, G reclaim, N next, E export, X paced export, V verify exports, q release");
#endif
      Serial.println("002-12 storage probe: p partitions, i SD init, r read burst, c check CMD0, f full frame, q stop/release");
    } else if (command == 'p' && !burst.active()) {
      reportPartitions();
    } else if (command == 'c' && panelReady && !burst.active() && drive == kNoDrive) {
      inspectIdleResponse(125000);
      inspectIdleResponse(400000);
    } else if (command == 'i' && panelReady && !burst.active()) {
      initCard();
    } else if (command == 'r' && !burst.active()) {
      if (!sectors) {
        Serial.println("sd read=unavailable");
      } else {
        burst.start(sectors);
        nextReadMs = millis();
        nextFrameMs = nextReadMs + 500;
        submitFrame(true);
      }
#ifdef ATLAS_SD_WRITE_FIXTURE
    } else if (command == 'M' && sectors && !fatAttempted && !burst.active()) {
      fatAttempted = true;
      if (!sd_fixture::attach(drive)) {
        Serial.println("fat mount=unavailable");
        releaseCard();
      }
    } else if (std::strchr("AZPGNEXV", command) && command != '\0') {
      if (command == 'A' || command == 'Z' || command == 'E') submitFrame(true);
      sd_fixture::command(command);
#endif
    } else if (command == 'f' && panelReady) {
      submitFrame(true);
    } else if (command == 'q') {
      burst.finishRead(false);
      releaseCard();
    }
  }
  if (burst.active()) {
    const uint32_t now = millis();
    if (static_cast<int32_t>(now - nextFrameMs) >= 0) {
      submitFrame(false);
      nextFrameMs = now + 500;
    }
    if (static_cast<int32_t>(now - nextReadMs) >= 0) {
      readSector();
      nextReadMs = millis() + 25;
    }
  }
  delay(1);
}
