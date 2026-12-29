#ifdef ATLAS_PRIVATE_FILES
#include "platforms/linux/private_files.h"
namespace records { using FixtureFiles = hoststorage::PrivateFiles; constexpr Status badHandle = Status::invalid; }
#else
#include "platforms/common/posix/record_files.h"
namespace records { using FixtureFiles = LittleFsFiles; constexpr Status badHandle = Status::io; }
#endif
#include "records/migration.h"
#include "contacts/contacts.h"
#include "messages/history.h"
#include "os/hal/blob_store.h"
#include "settings/settings.h"
#include "headless/fixture_storage.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

namespace {
std::vector<uint8_t> readFile(records::Files& files, const char* name) {
  int handle = -1;
  assert(files.open(name, false, handle) == records::Status::ok);
  std::vector<uint8_t> bytes;
  uint8_t buffer[128];
  size_t received = 0;
  do {
    assert(files.read(handle, buffer, sizeof(buffer), received) == records::Status::ok);
    bytes.insert(bytes.end(), buffer, buffer + received);
  } while (received != 0);
  assert(files.close(handle, false) == records::Status::ok);
  return bytes;
}
void writeFile(records::Files& files, const char* name, const std::vector<uint8_t>& bytes) {
  int handle = -1;
  assert(files.open(name, true, handle) == records::Status::ok);
  assert(files.write(handle, bytes.data(), bytes.size()) == records::Status::ok);
  assert(files.close(handle, true) == records::Status::ok);
}
std::vector<uint8_t> blob(const char* key) {
  std::vector<uint8_t> bytes(8192);
  size_t size = bytes.size();
  assert(storage::read(key, bytes.data(), size) == storage::ReadResult::ok);
  bytes.resize(size);
  return bytes;
}
void show(const char* name, const std::vector<uint8_t>& bytes) {
  std::cout << name << ' ';
  for (auto byte : bytes) std::cout << std::hex << std::setfill('0') << std::setw(2) << unsigned(byte);
  std::cout << '\n';
}
}

int main() {
  using records::Status;
  char directory[] = "/tmp/atlas-files-XXXXXX";
  assert(mkdtemp(directory) != nullptr);
  char resolved[4096]; assert(realpath(directory, resolved));
  const std::string absent = std::string(resolved) + "/not-created";
  records::FixtureFiles unavailable(absent.c_str()), invalid("relative"), files(resolved);
  int handle = -1;
  #ifdef ATLAS_PRIVATE_FILES
  assert(unavailable.open("test", true, handle) == Status::missing);
#else
  assert(unavailable.open("test", true, handle) == Status::unavailable);
#endif
  assert(access(absent.c_str(), F_OK) != 0);
  assert(invalid.open("test", true, handle) == Status::invalid);
  assert(files.open("missing", false, handle) == Status::missing);
  const std::vector<uint8_t> oldBytes{1, 2}, newBytes{3, 4, 5};
  writeFile(files, "atomic.rec", oldBytes);
  writeFile(files, "atomic.tmp", newBytes);
  assert(readFile(files, "atomic.rec") == oldBytes);
  assert(files.publish("atomic.tmp", "atomic.rec") == Status::ok);
  assert(readFile(files, "atomic.rec") == newBytes);
  assert(files.publish("absent.tmp", "atomic.rec") == Status::missing);
  writeFile(files, "discard.tmp", oldBytes);
  files.discard("discard.tmp");
  assert(files.open("discard.tmp", false, handle) == Status::missing);
  uint8_t byte = 0;
  size_t received = 99;
  assert(files.read(-1, &byte, 1, received) == records::badHandle && received == 0);
  assert(files.write(-1, &byte, 1) == records::badHandle);
  assert(files.close(-1, true) == records::badHandle);

  contacts::Book contacts;
  assert(contacts::insert(contacts, "Ada Example", "+12025550101") == contacts::ChangeResult::saved);
  settings::Values preferences;
  preferences.wifi = preferences.bluetooth = preferences.batterySaver = preferences.cellularMessages = true;
  assert(settings::save(preferences));
  messages::History history;
  messages::Message message;
  message.direction = messages::Direction::outgoing;
  message.status = messages::Status::uncertain;
  message.unixSeconds = 1797256800;
  message.deliveryId = 0x0102030405060708ULL;
  std::strcpy(message.address, "+12025550101");
  std::strcpy(message.body, "Fixture SMS");
  assert(messages::append(history, message) == messages::ChangeResult::saved);
  const auto beforeContacts = blob(contacts::storageKey);
  const auto beforePreferences = blob("preferences");
  const auto beforeSms = blob(messages::storageKey);
  fixture::failWrites(true);  // Migration must read, never replace, source blobs.
  records::MigrationInfo info;
  const auto migrated = records::migrateLegacy(files, info);
  assert(migrated.status == Status::ok && !migrated.alreadyCommitted);
  assert(info.contactCount == 1 && info.messageCount == 1);
  assert(info.preferences.wifi && info.preferences.bluetooth && info.preferences.batterySaver &&
         info.preferences.cellularMessages);
  const auto contactRecords = readFile(files, "contacts.rec");
  const auto messageRecords = readFile(files, "messages.rec");
  const auto marker = readFile(files, "migration.rec");
  show("contacts.rec", contactRecords);
  show("messages.rec", messageRecords);
  show("migration.rec", marker);
  assert(marker.size() == 20);
  assert(records::migrateLegacy(files, info).alreadyCommitted);
  assert(readFile(files, "contacts.rec") == contactRecords && readFile(files, "messages.rec") == messageRecords);
  assert(readFile(files, "migration.rec") == marker);
  files.discard("messages.rec");
  assert(records::migrateLegacy(files, info).status == Status::corrupt);
  assert(readFile(files, "migration.rec") == marker);
  assert(files.open("messages.rec", false, handle) == Status::missing);
  assert(blob(contacts::storageKey) == beforeContacts && blob("preferences") == beforePreferences &&
         blob(messages::storageKey) == beforeSms);
  for (const char* name : {"atomic.rec", "contacts.rec", "messages.rec", "migration.rec",
                           "contacts.tmp", "messages.tmp", "migration.tmp"}) files.discard(name);
  assert(rmdir(directory) == 0);
}
