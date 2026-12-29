#include "migration.h"

#include <algorithm>
#include <memory>
#include <new>

#include "store.h"
#include "file.h"
#include "wire.h"
#include "../contacts/contacts.h"
#include "../messages/history.h"

namespace {
using records::MigrationInfo;
using records::MigrationResult;
using records::MigrationStage;
using records::Status;
using namespace records::detail;

constexpr char kMarker[] = "migration.rec";
constexpr char kStagedMarker[] = "migration.tmp";
constexpr uint32_t kSignature = 0x014d5441;
constexpr size_t kMarkerSize = 20;

struct Legacy {
  contacts::Book contacts;
  messages::History messages;
  settings::Values preferences;
};

uint32_t preferenceBits(const settings::Values& value) {
  return (value.wifi ? 1u : 0u) | (value.bluetooth ? 2u : 0u) |
         (value.batterySaver ? 4u : 0u) | (value.cellularMessages ? 8u : 0u);
}

Status publishMarker(records::Files& files, const MigrationInfo& info) {
  File stage(files);
  auto status = stage.open(kStagedMarker, true);
  if (status != Status::ok) return status;
  uint8_t bytes[kMarkerSize];
  put32(bytes, kSignature);
  put32(bytes + 4, info.contactCount);
  put32(bytes + 8, info.messageCount);
  put32(bytes + 12, preferenceBits(info.preferences));
  put32(bytes + 16, checksum(bytes, 16));
  status = stage.write(bytes, sizeof(bytes));
  if (status != Status::ok) return status;
  status = stage.close(true);
  if (status != Status::ok) return status;
  status = files.publish(kStagedMarker, kMarker);
  if (status == Status::ok) stage.published();
  return status;
}
}

namespace records {
Status readMigration(Files& files, MigrationInfo& info) {
  File marker(files);
  auto status = marker.open(kMarker);
  if (status != Status::ok) return status;
  uint8_t bytes[kMarkerSize];
  status = marker.read(bytes, sizeof(bytes));
  if (status != Status::ok) return status;
  status = marker.end();
  if (status != Status::ok) return status;
  const uint32_t contactCount = get32(bytes + 4);
  const uint32_t messageCount = get32(bytes + 8);
  const uint32_t flags = get32(bytes + 12);
  if (get32(bytes) != kSignature || get32(bytes + 16) != checksum(bytes, 16) ||
      contactCount > contacts::maxEntries || messageCount > messages::maxEntries || flags > 15) {
    return Status::corrupt;
  }
  status = marker.close(false);
  if (status != Status::ok) return status;
  status = ContactStore(files).verify();
  if (status != Status::ok) return status == Status::missing ? Status::corrupt : status;
  status = MessageStore(files).verify();
  if (status != Status::ok) return status == Status::missing ? Status::corrupt : status;
  info.contactCount = contactCount;
  info.messageCount = messageCount;
  info.preferences.wifi = (flags & 1u) != 0;
  info.preferences.bluetooth = (flags & 2u) != 0;
  info.preferences.batterySaver = (flags & 4u) != 0;
  info.preferences.cellularMessages = (flags & 8u) != 0;
  return Status::ok;
}

MigrationResult migrateLegacy(Files& files, MigrationInfo& info) {
  auto status = readMigration(files, info);
  if (status != Status::missing) return {status, MigrationStage::marker, status == Status::ok};

  std::unique_ptr<Legacy> source(new (std::nothrow) Legacy);
  if (!source) return {Status::unavailable, MigrationStage::marker, false};
  if (contacts::load(source->contacts) == contacts::LoadResult::error) {
    return {Status::corrupt, MigrationStage::legacyContacts, false};
  }
  if (messages::load(source->messages) == messages::LoadResult::error) {
    return {Status::corrupt, MigrationStage::legacyMessages, false};
  }
  if (settings::load(source->preferences) == settings::LoadResult::error) {
    return {Status::corrupt, MigrationStage::legacyPreferences, false};
  }

  auto& book = source->contacts;
  std::sort(book.entries, book.entries + book.count,
            [](const contacts::Contact& a, const contacts::Contact& b) { return a.id < b.id; });
  ContactStore contactStore(files);
  status = contactStore.seed(book.count, book.nextId, [&book](uint32_t index) {
    Entry<contacts::Contact> entry;
    entry.id = book.entries[index].id;
    entry.value = book.entries[index];
    return entry;
  });
  if (status != Status::ok) return {status, MigrationStage::contacts, false};

  const auto& history = source->messages;
  MessageStore messageStore(files);
  status = messageStore.seed(history.count, history.count + 1, [&history](uint32_t index) {
    Entry<messages::Message> entry;
    entry.id = index + 1;
    entry.value = history.entries[index];
    return entry;
  });
  if (status != Status::ok) return {status, MigrationStage::messages, false};

  MigrationInfo candidate;
  candidate.contactCount = book.count;
  candidate.messageCount = history.count;
  candidate.preferences = source->preferences;
  status = publishMarker(files, candidate);
  if (status == Status::ok) status = readMigration(files, info);
  return {status, MigrationStage::marker, false};
}
}
