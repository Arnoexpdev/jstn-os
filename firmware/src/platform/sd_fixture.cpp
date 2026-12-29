#ifdef ATLAS_SD_WRITE_FIXTURE
#include "sd_fixture.h"

#include <Arduino.h>
#include <sd_diskio.h>
#include <esp_system.h>
#include <sys/stat.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

#include "../archive/archive.h"
#include "../diagnostics/export.h"
#include "../records/store.h"
#include "../platforms/common/posix/record_files.h"

namespace {
using records::Status;
using records::detail::File;
using records::detail::get32;
using records::detail::put32;

constexpr char mountPath[] = "/atlasfat";
constexpr char directory[] = "/atlasfat/AT15B001";
constexpr char identityName[] = "media.id";

// Archive names are immutable. For a diagnostic slot FAT requires a
// separate backup name before replacement. An interrupted replacement
// can still expose the old complete report through that backup.
class FatFiles final : public records::Files {
 public:
  bool pauseExport = false;

  Status open(const char* name, bool writing, int& handle) override {
    const auto status = files.open(name, writing, handle);
    if (status != Status::missing || writing || !diagnostic(name)) return status;
    char old[16];
    backupName(name, old);
    return files.open(old, false, handle);
  }

  Status read(int fd, uint8_t* data, size_t size, size_t& received) override {
    return files.read(fd, data, size, received);
  }

  Status write(int fd, const uint8_t* data, size_t size) override {
    if (!pauseExport) return files.write(fd, data, size);
    const size_t first = size / 2;
    const auto status = files.write(fd, data, first);
    if (status != Status::ok) return status;
    Serial.println("fat paced_export=waiting");
    delay(30000);
    return files.write(fd, data + first, size - first);
  }

  Status close(int fd, bool sync) override { return files.close(fd, sync); }
  void discard(const char* name) override { files.discard(name); }

  Status publish(const char* stage, const char* finalName) override {
    if (!diagnostic(finalName)) return files.publish(stage, finalName);
    int fd = -1;
    const auto existing = files.open(finalName, false, fd);
    if (existing != Status::ok && existing != Status::missing) return existing;
    char backup[16];
    backupName(finalName, backup);
    if (existing == Status::ok) {
      const auto closed = files.close(fd, false);
      if (closed != Status::ok) return closed;
      files.discard(backup);
      const auto saved = files.publish(finalName, backup);
      if (saved != Status::ok) return saved;
    }
    const auto moved = files.publish(stage, finalName);
    if (moved == Status::ok) files.discard(backup);
    return moved;
  }

 private:
  static bool diagnostic(const char* name) {
    return std::strlen(name) == 10 && std::strncmp(name, "diag-", 5) == 0 &&
           std::strcmp(name + 6, ".txt") == 0;
  }

  static void backupName(const char* name, char (&output)[16]) {
    std::snprintf(output, sizeof(output), "diag-%c.bak", name[5]);
  }

  records::LittleFsFiles files{directory};
};

// Only the fixture source and journal use RAM. They hold no user data.
class Journal final : public records::Files {
 public:
  Status open(const char* name, bool writing, int& fd) override {
    fd = std::strcmp(name, "archive.jrn") == 0 ? 0 : 1;
    if (!writing && sizes_[fd] == 0) {
      fd = -1;
      return Status::missing;
    }
    offset_[fd] = 0;
    if (writing) sizes_[fd] = 0;
    return Status::ok;
  }

  Status read(int fd, uint8_t* bytes, size_t size, size_t& received) override {
    received = std::min(size, sizes_[fd] - offset_[fd]);
    std::memcpy(bytes, bytes_[fd] + offset_[fd], received);
    offset_[fd] += received;
    return Status::ok;
  }

  Status write(int fd, const uint8_t* bytes, size_t size) override {
    if (size > sizeof(bytes_[fd]) - sizes_[fd]) return Status::full;
    std::memcpy(bytes_[fd] + sizes_[fd], bytes, size);
    sizes_[fd] += size;
    return Status::ok;
  }

  Status close(int, bool) override { return Status::ok; }
  void discard(const char*) override { sizes_[1] = 0; }

  Status publish(const char*, const char*) override {
    std::memcpy(bytes_[0], bytes_[1], sizes_[1]);
    sizes_[0] = sizes_[1];
    sizes_[1] = 0;
    return Status::ok;
  }

 private:
  uint8_t bytes_[2][64]{};
  size_t sizes_[2]{};
  size_t offset_[2]{};
};

class SyntheticSource final : public archive::Source {
 public:
  unsigned paceMs = 0;

  Status item(const archive::Batch& batch, uint32_t index, archive::Item& item) override {
    if (batch.id <= retiredId_) return Status::missing;
    delay(paceMs);
    item.id = index + 1;
    item.size = sizeof(item.bytes);
    for (size_t i = 0; i < item.size; ++i) {
      item.bytes[i] = static_cast<uint8_t>(i + index + batch.id);
    }
    return Status::ok;
  }

  Status retired(const archive::Batch& batch, bool& value) override {
    value = batch.id <= retiredId_;
    return Status::ok;
  }

  Status retire(const archive::Batch& batch) override {
    retiredId_ = batch.id;
    return Status::ok;
  }

 private:
  uint32_t retiredId_ = 0;
};

FatFiles card;
Journal journal;
SyntheticSource source;
archive::Archive copier(journal, card, source);
archive::Batch batch;
archive::Page page;
bool mounted = false;
uint32_t attachedIdentity = 0;
uint8_t exportSlot = 0;

Status identify(bool create) {
  File file(card);
  auto status = file.open(identityName);
  if (status == Status::ok) {
    uint8_t marker[8];
    status = file.read(marker, sizeof(marker));
    if (status != Status::ok) return status;
    status = file.end();
    if (status != Status::ok) return status;
    const uint32_t id = get32(marker);
    if (!id || get32(marker + 4) != ~id) return Status::corrupt;
    attachedIdentity = id;
    return file.close(false);
  }
  if (status != Status::missing || !create) return status;
  uint32_t id = esp_random();
  if (!id) id = 1;
  uint8_t marker[8];
  put32(marker, id);
  put32(marker + 4, ~id);
  constexpr char stage[] = "media.tmp";
  status = file.open(stage, true);
  if (status != Status::ok) return status;
  status = file.write(marker, sizeof(marker));
  if (status != Status::ok) return status;
  status = file.close(true);
  if (status != Status::ok) return status;
  status = card.publish(stage, identityName);
  if (status != Status::ok) return status;
  file.published();
  attachedIdentity = id;
  return Status::ok;
}

const char* label(Status status) {
  switch (status) {
    case Status::ok: return "ok";
    case Status::missing: return "missing";
    case Status::invalid: return "invalid";
    case Status::full: return "full";
    case Status::corrupt: return "corrupt";
    case Status::unavailable: return "unavailable";
    case Status::readOnly: return "read_only";
    case Status::conflict: return "conflict";
    case Status::io: return "io_error";
  }
  return "unknown";
}
}

namespace sd_fixture {
bool attach(unsigned char drive) {
  if (!sdcard_mount(drive, mountPath, 5, false)) return false;
  mounted = true;
  const bool created = ::mkdir(directory, 0700) == 0;
  if (!created && errno != EEXIST) return false;
  const auto status = identify(created);
  Serial.printf("fat mount=%s\n", label(status));
  return status == Status::ok;
}

void detach() {
  mounted = false;
  attachedIdentity = 0;
}

void command(char value) {
  if (!mounted || !attachedIdentity) {
    Serial.println("fat result=unavailable");
    return;
  }
  const auto started = micros();
  Status status = Status::invalid;
  if (!batch.id) {
    batch.id = 1;
    batch.media = attachedIdentity;
    batch.count = archive::maxBatch;
  }
  if (value == 'A' || value == 'Z') {
    source.paceMs = value == 'Z' ? 35 : 1;
    status = copier.copy(batch, attachedIdentity);
  } else if (value == 'G') {
    status = copier.reclaim(batch, attachedIdentity);
  } else if (value == 'P') {
    status = copier.page(batch, attachedIdentity, 0, page);
    if (status == Status::ok) Serial.printf("archive page_count=%u more=%d\n",
                                             static_cast<unsigned>(page.count), page.more);
  } else if (value == 'E' || value == 'X') {
    diagnostics::ExportSummary summary;
    summary.heapLow = ESP.getMinFreeHeap();
    card.pauseExport = value == 'X';
    status = diagnostics::exportSummary(card, exportSlot, summary);
    card.pauseExport = false;
    if (status == Status::ok) exportSlot = (exportSlot + 1) % diagnostics::exportSlots;
  } else if (value == 'V') {
    size_t verified = 0;
    status = Status::ok;
    for (unsigned slot = 0; slot < diagnostics::exportSlots; ++slot) {
      status = diagnostics::verifyExport(card, slot);
      if (status != Status::ok) break;
      ++verified;
    }
    Serial.printf("fat verified_exports=%u\n", static_cast<unsigned>(verified));
  } else if (value == 'N') {
    archive::Batch previous;
    archive::State state;
    status = copier.pending(previous, state);
    if (status == Status::ok) {
      if (state != archive::State::reclaimed || previous.id == UINT32_MAX ||
          previous.media != attachedIdentity) {
        status = Status::conflict;
      } else {
        batch.id = previous.id + 1;
      }
    }
  }
  Serial.printf("fat command=%c result=%s elapsed_us=%lu heap_min=%lu\n", value, label(status),
                micros() - started, static_cast<unsigned long>(ESP.getMinFreeHeap()));
}
}
#endif
