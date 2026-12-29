#include "Arduino.h"
#include "esp_littlefs.h"
#include "esp_partition.h"
#include "platform/record_mount.h"
#include "platform/console.h"
#include "platforms/common/posix/record_files.h"
#include "records/migration.h"
#include "contacts/contacts.h"
#include "messages/history.h"
#include "settings/settings.h"
#include "os/hal/blob_store.h"
#include "headless/fixture_storage.h"

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

MountFixtureSerial Serial;
namespace {
struct Scenario {
  explicit Scenario(const char* title) : name(title) {}
  const char* name;
  bool exists = true;
  uint32_t address = 0xc10000;
  uint32_t size = 0x80000;
  long dirty = -1;
  long readFailure = -1;
  int formatError = ESP_OK;
  int mountError = ESP_OK;
};
const Scenario* active = nullptr;
esp_partition_t partition{};
size_t reads = 0, formats = 0, mounts = 0, finds = 0;
std::vector<std::string> events;
char fixtureMountPath[64]{};
records::LittleFsFiles smsFiles(fixtureMountPath);
bool smsStorageReady = false;
bool mountOnly = false;

#include "boot_binding.inc"

bool initialize() {
  if (mountOnly) {
    smsStorageReady = record_mount::mount();
    return smsStorageReady;
  }
  return initializeSmsStorage();
}

void reset(const Scenario& scenario) {
  active = &scenario;
  partition.address = scenario.address;
  partition.size = scenario.size;
  reads = formats = mounts = finds = 0;
  smsStorageReady = false;
  events.clear();
}
std::string quote(const std::string& value) {
  std::string out = "\"";
  for (char c : value) {
    if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if (c == '\\' || c == '"') { out += '\\'; out += c; }
    else out += c;
  }
  return out + '"';
}
std::vector<uint8_t> sourceBlob(const char* key) {
  std::vector<uint8_t> bytes(8192);
  size_t size = bytes.size();
  assert(storage::read(key, bytes.data(), size) == storage::ReadResult::ok);
  bytes.resize(size);
  return bytes;
}
std::string marker() {
  int handle = -1;
  const auto opened = smsFiles.open("migration.rec", false, handle);
  if (opened == records::Status::missing) return "";
  assert(opened == records::Status::ok);
  uint8_t bytes[20];
  size_t received = 0;
  assert(smsFiles.read(handle, bytes, sizeof(bytes), received) == records::Status::ok);
  assert(received == sizeof(bytes));
  assert(smsFiles.close(handle, false) == records::Status::ok);
  std::ostringstream out;
  for (auto byte : bytes) out << std::hex << std::setfill('0') << std::setw(2) << unsigned(byte);
  return out.str();
}
void report(const char* name, bool ready) {
  std::cout << "{\"case\":" << quote(name) << ",\"ready\":" << (ready ? "true" : "false")
            << ",\"reads\":" << reads << ",\"formats\":" << formats << ",\"mounts\":" << mounts
            << ",\"marker\":" << quote(marker()) << ",\"events\":[";
  for (size_t i = 0; i < events.size();) {
    size_t next = i + 1;
    while (next < events.size() && events[next] == events[i]) ++next;
    if (i != 0) std::cout << ',';
    std::string event = events[i];
    if (next - i > 1) event += "*" + std::to_string(next - i);
    std::cout << quote(event);
    i = next;
  }
  std::cout << "]}\n";
}
void seed() {
  fixture::failReads(false);
  fixture::failWrites(false);
  contacts::Book book;
  assert(contacts::insert(book, "Ada Example", "+12025550101") == contacts::ChangeResult::saved);
  settings::Values values;
  values.wifi = values.bluetooth = values.batterySaver = values.cellularMessages = true;
  assert(settings::save(values));
  messages::History history;
  messages::Message message;
  message.direction = messages::Direction::outgoing;
  message.status = messages::Status::uncertain;
  message.unixSeconds = 1797256800;
  message.deliveryId = 0x0102030405060708ULL;
  std::strcpy(message.address, "+12025550101");
  std::strcpy(message.body, "Fixture SMS");
  assert(messages::append(history, message) == messages::ChangeResult::saved);
  fixture::failWrites(true);
}
void run(const Scenario& scenario, bool expected, size_t expectedReads,
         size_t expectedFormats, size_t expectedMounts, bool sourceError = false, bool restart = false) {
  char directory[] = "/tmp/atlas-mount-XXXXXX";
  assert(mkdtemp(directory) != nullptr);
  std::strcpy(fixtureMountPath, directory);
  seed();
  const auto beforeContacts = sourceBlob(contacts::storageKey);
  const auto beforePreferences = sourceBlob("preferences");
  const auto beforeSms = sourceBlob(messages::storageKey);
  fixture::failReads(sourceError);
  reset(scenario);
  const bool ready = initialize();
  assert(ready == expected && smsStorageReady == expected);
  assert(finds == 1 && reads == expectedReads && formats == expectedFormats && mounts == expectedMounts);
  report(scenario.name, ready);
  if (!ready) {
    assert(marker().empty());
    for (const char* file : {"contacts.rec", "messages.rec"}) {
      int handle = -1;
      assert(smsFiles.open(file, false, handle) == records::Status::missing);
    }
  }
  if (restart) {
    const auto savedMarker = marker();
    assert(!savedMarker.empty());
    fixture::failReads(true); // A committed marker must bypass legacy reads.
    reset(scenario);
    assert(initializeSmsStorage() && smsStorageReady && marker() == savedMarker);
    report("committed_restart", true);
    smsFiles.discard("messages.rec");
    reset(scenario);
    assert(!initializeSmsStorage() && !smsStorageReady && marker() == savedMarker);
    int handle = -1;
    assert(smsFiles.open("messages.rec", false, handle) == records::Status::missing);
    report("committed_missing_store", false);
  }
  fixture::failReads(false);
  assert(sourceBlob(contacts::storageKey) == beforeContacts && sourceBlob("preferences") == beforePreferences &&
         sourceBlob(messages::storageKey) == beforeSms);
  for (const char* file : {"contacts.rec", "contacts.tmp", "messages.rec", "messages.tmp",
                           "migration.rec", "migration.tmp"}) smsFiles.discard(file);
  assert(rmdir(directory) == 0);
}
}

void MountFixtureSerial::println(const char* text) { events.push_back(std::string("serial:") + text + "\n"); }
void MountFixtureSerial::printf(const char* format, ...) {
  char text[512];
  va_list arguments;
  va_start(arguments, format);
  const int count = std::vsnprintf(text, sizeof(text), format, arguments);
  va_end(arguments);
  assert(count >= 0 && static_cast<size_t>(count) < sizeof(text));
  events.push_back(std::string("serial:") + text);
}
const esp_partition_t* esp_partition_find_first(int type, int subtype, const char* label) {
  assert(type == ESP_PARTITION_TYPE_DATA && subtype == ESP_PARTITION_SUBTYPE_ANY);
  assert(std::strcmp(label, "atlasdata") == 0);
  ++finds;
  events.push_back("find:atlasdata:data:any");
  return active->exists ? &partition : nullptr;
}
esp_err_t esp_partition_read(const esp_partition_t* part, size_t offset, void* data, size_t size) {
  assert(part == &partition && size == 1024 && offset == reads * 1024 && offset + size <= partition.size);
  ++reads;
  events.push_back("read:1024");
  if (static_cast<long>(offset) == active->readFailure) return ESP_FAIL;
  std::memset(data, 0xff, size);
  if (active->dirty >= static_cast<long>(offset) && active->dirty < static_cast<long>(offset + size))
    static_cast<uint8_t*>(data)[active->dirty - offset] = 0;
  return ESP_OK;
}
esp_err_t esp_littlefs_format_partition(const esp_partition_t* part) {
  assert(part == &partition && active->dirty < 0 && reads == 512);
  ++formats;
  events.push_back("format:atlasdata");
  return active->formatError;
}
esp_err_t esp_vfs_littlefs_register(const esp_vfs_littlefs_conf_t* config) {
  assert(std::strcmp(config->base_path, "/atlasdata") == 0);
  assert(std::strcmp(config->partition_label, "atlasdata") == 0 && config->partition == nullptr);
  assert(!config->format_if_mount_failed && !config->read_only && !config->dont_mount && !config->grow_on_mount);
  ++mounts;
  events.push_back("register:/atlasdata:atlasdata:flags=0");
  return active->mountError;
}

int main(int argc, char** argv) {
  assert(argc == 1 || (argc == 2 && std::strcmp(argv[1], "--mount-only") == 0));
  mountOnly = argc == 2;
  Scenario missing("missing_partition"); missing.exists = false;
  run(missing, false, 0, 0, 0);
  Scenario address("wrong_address"); address.address = 0xc00000;
  run(address, false, 0, 0, 0);
  Scenario size("wrong_size"); size.size = 0x40000;
  run(size, false, 0, 0, 0);
  Scenario firstRead("first_read_error"); firstRead.readFailure = 0;
  run(firstRead, false, 1, 0, 0);
  Scenario laterRead("later_read_error"); laterRead.readFailure = 1024;
  run(laterRead, false, 2, 0, 0);
  run(Scenario("erased_ready"), true, 512, 1, 1);
  Scenario formatError("format_error"); formatError.formatError = ESP_FAIL;
  run(formatError, false, 512, 1, 0);
  Scenario used("used_ready"); used.dirty = 0;
  run(used, true, 1, 0, 1, false, !mountOnly);
  Scenario partial("partly_erased"); partial.dirty = 1041;
  run(partial, true, 2, 0, 1);
  Scenario last("last_byte_used"); last.dirty = 0x7ffff;
  run(last, true, 512, 0, 1);
  Scenario mountError("used_mount_error"); mountError.dirty = 0; mountError.mountError = ESP_FAIL;
  run(mountError, false, 1, 0, 1);
  Scenario erasedMountError("erased_mount_error"); erasedMountError.mountError = ESP_FAIL;
  run(erasedMountError, false, 512, 1, 1);
  Scenario stopped("stop_after_nonblank"); stopped.dirty = 0; stopped.readFailure = 1024;
  run(stopped, true, 1, 0, 1);
  Scenario migrationError("migration_read_error"); migrationError.dirty = 0;
  if (!mountOnly) run(migrationError, false, 1, 0, 1, true);
}
