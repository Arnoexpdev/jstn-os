#include "os/hal/blob_store.h"
#include "contacts/contacts.h"
#include "headless/fixture_storage.h"
#include "messages/history.h"
#include "settings/settings.h"
#include "shell/statistics.h"

#include <cassert>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {
std::vector<unsigned char> raw(const char* key) {
  std::vector<unsigned char> bytes(8192);
  size_t size = bytes.size();
  assert(storage::read(key, bytes.data(), size) == storage::ReadResult::ok);
  bytes.resize(size);
  return bytes;
}

void show(const char* key) {
  std::cout << key << ' ';
  for (const auto byte : raw(key)) {
    std::cout << std::hex << std::setfill('0') << std::setw(2) << static_cast<unsigned>(byte);
  }
  std::cout << '\n';
}
}

int main() {
  unsigned char buffer[8] = {0x5a};
  size_t size = sizeof(buffer);
  assert(storage::read("absent", buffer, size) == storage::ReadResult::missing);
  assert(size == sizeof(buffer) && buffer[0] == 0x5a);
  assert(storage::read(nullptr, buffer, size) == storage::ReadResult::error);
  assert(storage::read("absent", nullptr, size) == storage::ReadResult::error);
  size = 0;
  assert(storage::read("absent", buffer, size) == storage::ReadResult::error && size == 0);
  assert(!storage::write(nullptr, buffer, 1));
  assert(!storage::write("invalid", nullptr, 1));
  assert(!storage::write("invalid", buffer, 0));
  assert(fixture::blobCount() == 0);

  const auto capacity = storage::capacity();
  assert(capacity.totalEntries == 0 && capacity.freeEntries == 0);
  shell::StatisticsSnapshot statistics;
  statistics.nvs = capacity;
  assert(std::strcmp(shell::formatStatistics(statistics).nvs, "Unavailable") == 0);
  statistics.nvs.freeEntries = 2;
  statistics.nvs.totalEntries = 1;
  assert(std::strcmp(shell::formatStatistics(statistics).nvs, "Unavailable") == 0);

  contacts::Book book;
  assert(contacts::load(book) == contacts::LoadResult::empty);
  assert(contacts::insert(book, "Ada Example", "+12025550101") == contacts::ChangeResult::saved);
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

  // The external verifier compares these exact bytes with the pre-extraction codecs.
  show(contacts::storageKey);
  show("preferences");
  show(messages::storageKey);
  const auto contactBytes = raw(contacts::storageKey);
  const auto preferenceBytes = raw("preferences");
  const auto historyBytes = raw(messages::storageKey);
  size = 1;
  buffer[0] = 0x5a;
  assert(storage::read(contacts::storageKey, buffer, size) == storage::ReadResult::error);
  assert(size == 1 && buffer[0] == 0x5a);

  fixture::failReads(true);
  assert(contacts::load(book) == contacts::LoadResult::error && book.count == 1);
  assert(messages::load(history) == messages::LoadResult::error && history.count == 1);
  settings::Values failedPreferences = preferences;
  assert(settings::load(failedPreferences) == settings::LoadResult::error);
  assert(!failedPreferences.wifi && !failedPreferences.bluetooth &&
         !failedPreferences.batterySaver && !failedPreferences.cellularMessages);
  fixture::failReads(false);

  fixture::failWrites(true);
  assert(contacts::update(book, book.entries[0].id, "Rejected", "123") == contacts::ChangeResult::writeFailed);
  assert(std::strcmp(book.entries[0].name, "Ada Example") == 0);
  assert(contacts::remove(book, book.entries[0].id) == contacts::ChangeResult::writeFailed && book.count == 1);
  assert(messages::append(history, message) == messages::ChangeResult::writeFailed && history.count == 1);
  assert(messages::setOutgoingStatus(history, 0, messages::Status::sent) == messages::ChangeResult::writeFailed);
  assert(history.entries[0].status == messages::Status::uncertain);
  settings::State settingsState;
  settingsState.saved = preferences;
  const settings::Radio unusedRadio{nullptr, nullptr};
  settings::toggle(settingsState, settings::Item::batterySaver, unusedRadio, unusedRadio);
  assert(settingsState.error == settings::Error::save && settingsState.saved.batterySaver);
  assert(raw(contacts::storageKey) == contactBytes && raw("preferences") == preferenceBytes &&
         raw(messages::storageKey) == historyBytes);
  fixture::failWrites(false);

  contacts::Book reopened;
  assert(contacts::load(reopened) == contacts::LoadResult::ready && reopened.count == 1);
  assert(messages::load(history) == messages::LoadResult::ready &&
         history.entries[0].deliveryId == message.deliveryId);
  settings::Values loaded;
  assert(settings::load(loaded) == settings::LoadResult::saved && loaded.wifi &&
         loaded.bluetooth && loaded.batterySaver && loaded.cellularMessages);

  // Existing v1 legacy SMS compatibility: no delivery identity in that layout.
  auto legacy = historyBytes;
  legacy[0] = 1;
  legacy.resize(legacy.size() - 8);
  assert(storage::write(messages::storageKey, legacy.data(), legacy.size()));
  assert(messages::load(history) == messages::LoadResult::ready && history.count == 1);
  assert(history.entries[0].deliveryId == 0 && history.entries[0].unixSeconds == message.unixSeconds);
  fixture::corruptContacts();
  assert(contacts::load(reopened) == contacts::LoadResult::error && reopened.count == 1);
  const unsigned char corrupt[] = {9, 7};
  assert(storage::write("preferences", corrupt, sizeof(corrupt)));
  assert(settings::load(loaded) == settings::LoadResult::error && !loaded.wifi);
}
