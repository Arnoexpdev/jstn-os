#ifdef ATLAS_MAPS_DEVICE
#include "../maps/service.h"
#include "../maps/nmea.h"
#include "../boards/t-deck-pro/buses.h"
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <sd_diskio.h>
#include <esp_heap_caps.h>
#include <freertos/semphr.h>
#include <atomic>

namespace {
class Device final : public maps::Port, public maps::Source {
  maps::Nmea nmea;
  bool enabled = false, heard = false;
  uint32_t baud = 38400, started = 0;
  QueueHandle_t jobs = nullptr;
  SemaphoreHandle_t lock = nullptr;
  std::atomic<uint32_t> epoch{0};
  std::atomic<uint32_t> submitted{0}, completed{0};
  uint32_t working = 0;
  struct Work {
    maps::Request request;
    uint32_t epoch;
  };
  maps::Result result;
  bool ready = false, unavailable = false;
  FILE* file = nullptr;
  maps::data::Memory* memory = nullptr;
  unsigned reads = 0;

  void run() {
    Work work;
    for (;;) {
      if (xQueueReceive(jobs, &work, portMAX_DELAY) != pdTRUE) continue;
      xSemaphoreTake(lock, portMAX_DELAY);
      working = work.epoch;
      ready = false;
      result.serial = work.request.serial;
      result.status = maps::Status::limit;
      if (!memory) {
        void* p = heap_caps_malloc(sizeof(maps::data::Memory), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (p) memory = new (p) maps::data::Memory;
      }
      if (memory && !cancelled()) process(work.request);
      ready = !cancelled();
      xSemaphoreGive(lock);
      completed = work.epoch;
    }
  }
  void process(const maps::Request& q) {
    result.status = maps::Status::noMap;
    // The display already initialized the shared bus. Mount without formatting.
    uint8_t drive = sdcard_init(board::sdCs, &SPI, board::SpiConfig::cardClockHz);
    if (drive == 0xff) return;
    if (sdcard_mount(drive, "/atlasmap", 1, false)) {
      file = std::fopen("/atlasmap/BLR.MAP", "rb");
      if (file) {
        maps::Engine engine(*memory, *this);
        result.status = engine.run(q, result);
        std::fclose(file);
        file = nullptr;
      }
      sdcard_unmount(drive);
    }
    SPI.beginTransaction(SPISettings(board::SpiConfig::cardClockHz, MSBFIRST, SPI_MODE0));
    sdcard_uninit(drive);
    digitalWrite(board::sdCs, HIGH);
    SPI.endTransaction();
  }
  bool init() {
    if (jobs) return !unavailable;
    jobs = xQueueCreate(1, sizeof(Work));
    if (!jobs) return false;
    lock = xSemaphoreCreateMutex();
    return lock && xTaskCreatePinnedToCore([](void* p) { static_cast<Device*>(p)->run(); },
                                           "atlas-map", 8192, this, 1, nullptr, 0) == pdPASS;
  }

 public:
  Device() { maps::port() = this; }
  bool read(uint32_t block, uint8_t* p) override {
    if (!(++reads % 16)) vTaskDelay(1);
    return !std::fseek(file, long(block * 4096), SEEK_SET) && std::fread(p, 1, 4096, file) == 4096;
  }
  bool cancelled() override { return working != epoch.load(); }
  bool idle() override { return submitted.load() == completed.load(); }
  void cancel() override {
    if (submitted.load() == epoch.load()) ++epoch;
  }
  void gps(bool active, uint32_t now, maps::Fix& fix) override {
    if (active != enabled) {
      enabled = active;
      if (!active) {
        ++epoch;
        Serial2.end();
        digitalWrite(board::gpsEnable, LOW);
        return;
      }
      pinMode(board::gpsEnable, OUTPUT);
      digitalWrite(board::gpsEnable, HIGH);
      started = now;
      heard = false;
      nmea = maps::Nmea{};
      Serial2.begin(baud, SERIAL_8N1, board::gpsRx, board::gpsTx);
    }
    if (!active) return;
    for (int n = 0; n < 256 && Serial2.available(); ++n)
      if (nmea.feed(char(Serial2.read()), now, fix)) heard = true;
    if (!heard && now - started >= 5000) {
      baud = baud == 38400 ? 9600 : 38400;
      Serial2.updateBaudRate(baud);
      started = now;
    }
  }
  void submit(const maps::Request& q) override {
    if (unavailable || !init()) {
      unavailable = true;
      return;
    }
    Work work{q, ++epoch};
    submitted = work.epoch;
    xQueueOverwrite(jobs, &work);
  }
  bool poll(uint32_t serial, maps::Result& out) override {
    if (unavailable) {
      out.status = maps::Status::limit;
      return true;
    }
    if (!lock || !xSemaphoreTake(lock, 0)) return false;
    const bool done = ready && result.serial == serial && !cancelled();
    if (done) {
      out = result;
      ready = false;
    }
    xSemaphoreGive(lock);
    return done;
  }
};
Device device;
}  // namespace
#endif
