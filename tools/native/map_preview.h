#pragma once
#include "maps/service.h"
#include <cstdlib>
#include <memory>

namespace preview {
// Opt-in, local file only. A simulated position is always marked in the UI.
class MapPort final : public maps::Port, public maps::Source {
  std::unique_ptr<maps::data::Memory> memory;
  maps::Result result;
  FILE* file = nullptr;
  bool ready = false;

 public:
  bool read(uint32_t block, uint8_t* p) override {
    return !std::fseek(file, long(block * 4096), SEEK_SET) && std::fread(p, 1, 4096, file) == 4096;
  }
  bool cancelled() override { return false; }
  bool idle() override { return true; }
  void gps(bool active, uint32_t now, maps::Fix& fix) override {
    if (!active) return;
    const char* input = std::getenv("ATLAS_SIM_GPS");
    double lat = 0, lon = 0;
    char extra = 0;
    if (!input || std::sscanf(input, "%lf,%lf%c", &lat, &lon, &extra) != 2 ||
        !(std::fabs(lat) <= 90 && std::fabs(lon) <= 180))
      return;
    fix.valid = true;
    fix.simulated = true;
    fix.at = now;
    fix.point = {int32_t(std::round(lon * 1e6)), int32_t(std::round(lat * 1e6))};
  }
  void submit(const maps::Request& request) override {
    ready = true;
    result.serial = request.serial;
    result.status = maps::Status::noMap;
    const char* path = std::getenv("ATLAS_MAP");
    if (!path || *path != '/' || !(file = std::fopen(path, "rb"))) return;
    if (!memory) memory.reset(new maps::data::Memory);
    maps::Engine engine(*memory, *this);
    result.status = engine.run(request, result);
    std::fclose(file);
    file = nullptr;
  }
  bool poll(uint32_t id, maps::Result& out) override {
    if (!ready || result.serial != id) return false;
    ready = false;
    out = result;
    return true;
  }
};
}  // namespace preview
