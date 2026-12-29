#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "lfs.h"
#include "../src/os/hal/blob_store.h"
#include "../src/records/store.h"
#include "../src/contacts/contacts.h"
#include "../src/records/migration.h"
#include "../src/records/inbox.h"
#include "../src/records/sms_records.h"
#include "../src/messages/sms_service.h"
#include "../src/records/tombstones.h"

namespace {
using records::Status;
constexpr size_t blockSize = 4096;
constexpr size_t blockCount = 128;
constexpr size_t cacheSize = 512;
using Image = std::array<uint8_t, blockSize * blockCount>;

struct Flash {
  Image image;
  size_t calls = 0;
  size_t programmed = 0;
  size_t erases = 0;
  size_t cut = 0;
  bool failed = false;

  bool stop() {
    ++calls;
    if (cut == calls) failed = true;
    return failed;
  }

  void resetCounters() {
    calls = programmed = erases = cut = 0;
    failed = false;
  }
};

Flash& flash(const lfs_config* cfg) { return *static_cast<Flash*>(cfg->context); }

int readBlock(const lfs_config* cfg, lfs_block_t block, lfs_off_t offset,
              void* buffer, lfs_size_t size) {
  auto& device = flash(cfg);
  if (device.failed) return LFS_ERR_IO;
  std::memcpy(buffer, device.image.data() + block * blockSize + offset, size);
  return 0;
}

int programBlock(const lfs_config* cfg, lfs_block_t block, lfs_off_t offset,
                 const void* buffer, lfs_size_t size) {
  auto& device = flash(cfg);
  const bool interrupted = device.stop();
  const auto* input = static_cast<const uint8_t*>(buffer);
  auto* output = device.image.data() + block * blockSize + offset;
  const auto written = interrupted ? (device.calls == device.cut ? size / 2 : 0) : size;
  for (size_t i = 0; i < written; ++i) {
    assert((output[i] & input[i]) == input[i]);
    output[i] &= input[i];
  }
  device.programmed += written;
  return interrupted ? LFS_ERR_IO : 0;
}

int eraseBlock(const lfs_config* cfg, lfs_block_t block) {
  auto& device = flash(cfg);
  if (device.stop()) {
    if (device.calls == device.cut) std::memset(device.image.data() + block * blockSize, 0xff, blockSize / 2);
    return LFS_ERR_IO;
  }
  std::memset(device.image.data() + block * blockSize, 0xff, blockSize);
  ++device.erases;
  return 0;
}

int syncBlock(const lfs_config* cfg) { return flash(cfg).stop() ? LFS_ERR_IO : 0; }

Status convert(int result) {
  switch (result) {
    case LFS_ERR_OK: return Status::ok;
    case LFS_ERR_NOENT: return Status::missing;
    case LFS_ERR_CORRUPT: return Status::corrupt;
    case LFS_ERR_NOSPC: return Status::full;
    default: return Status::io;
  }
}

class Fixture final : public records::Files {
 public:
  explicit Fixture(Flash& device) {
    config.context = &device;
    config.read = readBlock;
    config.prog = programBlock;
    config.erase = eraseBlock;
    config.sync = syncBlock;
    config.read_size = 128;
    config.prog_size = 128;
    config.block_size = blockSize;
    config.block_count = blockCount;
    config.block_cycles = 512;
    config.cache_size = cacheSize;
    config.lookahead_size = 128;
    config.read_buffer = readBuffer;
    config.prog_buffer = programBuffer;
    config.lookahead_buffer = lookahead;
    for (auto& slot : slots) slot.config.buffer = slot.buffer;
  }

  void format() { assert(lfs_format(&fs, &config) == 0); }
  void mount() { assert(lfs_mount(&fs, &config) == 0); }
  void unmount() { assert(lfs_unmount(&fs) == 0); }
  lfs_ssize_t usedBlocks() { return lfs_fs_size(&fs); }

  Status open(const char* name, bool writing, int& handle) override {
    for (int i = 0; i < 2; ++i) {
      auto& slot = slots[i];
      if (slot.used) continue;
      const int flags = writing ? LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC : LFS_O_RDONLY;
      const int result = lfs_file_opencfg(&fs, &slot.file, name, flags, &slot.config);
      if (result != 0) return convert(result);
      slot.used = true;
      handle = i;
      return Status::ok;
    }
    return Status::io;
  }

  Status read(int handle, uint8_t* data, size_t size, size_t& received) override {
    const auto result = lfs_file_read(&fs, &slots[handle].file, data, size);
    if (result < 0) return convert(result);
    received = static_cast<size_t>(result);
    return Status::ok;
  }

  Status write(int handle, const uint8_t* data, size_t size) override {
    const auto result = lfs_file_write(&fs, &slots[handle].file, data, size);
    return result == static_cast<lfs_ssize_t>(size) ? Status::ok
         : result < 0 ? convert(result) : Status::io;
  }

  Status close(int handle, bool sync) override {
    auto& slot = slots[handle];
    const int result = sync ? lfs_file_sync(&fs, &slot.file) : 0;
    const int closed = lfs_file_close(&fs, &slot.file);
    slot.used = false;
    return convert(result == 0 ? closed : result);
  }

  void discard(const char* staged) override { lfs_remove(&fs, staged); }

  Status publish(const char* staged, const char* committed) override {
    return convert(lfs_rename(&fs, staged, committed));
  }

  Status sync(int handle) { return convert(lfs_file_sync(&fs, &slots[handle].file)); }
  void remove(const char* name) { assert(lfs_remove(&fs, name) == 0); }

  void overwriteByte(const char* name, lfs_off_t offset, uint8_t value) {
    lfs_file_t file{};
    assert(lfs_file_open(&fs, &file, name, LFS_O_RDWR) == 0);
    assert(lfs_file_seek(&fs, &file, offset, LFS_SEEK_SET) == static_cast<lfs_soff_t>(offset));
    assert(lfs_file_write(&fs, &file, &value, 1) == 1);
    assert(lfs_file_close(&fs, &file) == 0);
  }

  void appendByte(const char* name, uint8_t value) {
    lfs_file_t file{};
    assert(lfs_file_open(&fs, &file, name, LFS_O_WRONLY | LFS_O_APPEND) == 0);
    assert(lfs_file_write(&fs, &file, &value, 1) == 1);
    assert(lfs_file_close(&fs, &file) == 0);
  }

 private:
  struct Slot {
    lfs_file_t file{};
    lfs_file_config config{};
    uint8_t buffer[cacheSize];
    bool used = false;
  };
  lfs_t fs{};
  lfs_config config{};
  Slot slots[2];
  uint8_t readBuffer[cacheSize];
  uint8_t programBuffer[cacheSize];
  uint8_t lookahead[128];
};

Flash device;
Image populated;
Image faultBaseline;
std::map<std::string, std::vector<uint8_t>> legacyNvs;
unsigned legacyWrites = 0;

contacts::Contact makeContact(const char* name) {
  contacts::Contact contact;
  std::strcpy(contact.name, name);
  std::strcpy(contact.number, "+12025550101");
  return contact;
}

messages::Message makeMessage() {
  messages::Message message;
  std::strcpy(message.address, "+12025550101");
  std::memset(message.body, 'x', sizeof(message.body) - 1);
  message.unixSeconds = 123456789;
  message.deliveryId = UINT64_C(0x123456789abcdef);
  return message;
}

void exerciseCapacity() {
  device.image.fill(0xff);
  Fixture fs(device);
  fs.format();
  fs.mount();
  records::ContactStore contacts(fs);
  records::MessageStore messages(fs);
  records::Page<contacts::Contact> phonePage;
  assert(contacts.page(0, 8, phonePage) == Status::ok && phonePage.count == 0);
  const auto contact = makeContact("Synthetic contact");
  auto message = makeMessage();
  uint32_t id = 0;
  for (uint32_t i = 1; i <= contacts.limit; ++i) {
    assert(contacts.add(contact, id) == Status::ok && id == i);
  }
  assert(contacts.add(contact, id) == Status::full && id == contacts.limit);
  for (uint32_t i = 1; i < messages.limit; ++i) {
    assert(messages.add(message, id) == Status::ok && id == i);
  }
  const auto started = std::chrono::steady_clock::now();
  device.resetCounters();
  assert(messages.add(message, id) == Status::ok && id == messages.limit);
  const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
      std::chrono::steady_clock::now() - started).count();
  std::printf("full append: %zu B programmed, %zu block erases, %lld us host time; %ld live blocks\n",
              device.programmed, device.erases, static_cast<long long>(elapsed),
              static_cast<long>(fs.usedBlocks()));
  assert(messages.add(message, id) == Status::full);
  uint32_t storedCount = 0;
  uint32_t scanned = 0;
  assert(messages.visit([&](const records::Entry<messages::Message>& entry) {
    assert(storedCount == messages.limit);
    assert(entry.id == ++scanned);
  }, &storedCount) == Status::ok);
  assert(scanned == storedCount);
  fs.unmount();

  Fixture reboot(device);
  reboot.mount();
  records::ContactStore savedContacts(reboot);
  records::MessageStore savedMessages(reboot);
  records::Page<messages::Message> page;
  uint32_t cursor = 0;
  unsigned seen = 0;
  do {
    assert(savedMessages.page(cursor, 7, page) == Status::ok);
    for (size_t i = 0; i < page.count; ++i) {
      assert(page.entries[i].id == ++seen);
      assert(page.entries[i].value.deliveryId == message.deliveryId);
      assert(page.entries[i].value.unixSeconds == message.unixSeconds);
      assert(std::strcmp(page.entries[i].value.body, message.body) == 0);
    }
    cursor = page.next;
  } while (page.more);
  assert(seen == savedMessages.limit);

  assert(savedContacts.update(64, makeContact("Updated contact")) == Status::ok);
  assert(savedContacts.page(63, 1, phonePage) == Status::ok && phonePage.entries[0].value.id == 64);
  assert(std::strcmp(phonePage.entries[0].value.name, "Updated contact") == 0);
  assert(savedContacts.remove(64) == Status::ok);
  assert(savedContacts.page(64, 1, phonePage) == Status::ok && phonePage.next == 65);
  assert(savedContacts.add(contact, id) == Status::ok && id == 129);
  assert(savedContacts.remove(64) == Status::missing);
  assert(savedContacts.add(makeContact(" "), id) == Status::invalid);
  const auto beforeDelete = reboot.usedBlocks();
  for (uint32_t i = 1; i <= 32; ++i) assert(savedMessages.remove(i) == Status::ok);
  assert(reboot.usedBlocks() < beforeDelete);
  assert(savedMessages.page(32, 8, page) == Status::ok && page.entries[0].id == 33);
  assert(savedMessages.add(message, id) == Status::ok && id == 257);
  message.direction = messages::Direction::outgoing;
  message.status = messages::Status::sent;
  assert(savedMessages.update(id, message) == Status::ok);
  assert(savedMessages.page(id - 1, 1, page) == Status::ok && page.entries[0].id == id);
  assert(page.entries[0].value.status == messages::Status::sent);
  assert(savedMessages.page(0, 0, page) == Status::invalid);
  reboot.unmount();
  populated = device.image;
}

void exerciseFullAndCorrupt() {
  device.image = populated;
  Fixture fs(device);
  fs.mount();
  records::MessageStore messages(fs);
  records::Page<messages::Message> page;
  int filler = -1;
  assert(fs.open("filler", true, filler) == Status::ok);
  uint8_t padding[blockSize]{};
  Status status = Status::ok;
  while (status == Status::ok) {
    status = fs.write(filler, padding, sizeof(padding));
    if (status == Status::ok) status = fs.sync(filler);
  }
  assert(status == Status::full);
  fs.close(filler, false);
  uint32_t id = 42;
  assert(messages.add(makeMessage(), id) == Status::full && id == 42);
  assert(messages.page(32, 1, page) == Status::ok && page.next == 33);
  fs.remove("filler");
  assert(messages.add(makeMessage(), id) == Status::ok && id == 258);

  // Corrupt application payload without corrupting LittleFS metadata.
  fs.overwriteByte("messages.rec", 20, 0xff);
  assert(messages.page(0, 8, page) == Status::corrupt && page.count == 0);
  assert(messages.remove(33) == Status::corrupt);

  int handle = -1;
  assert(fs.open("messages.rec", true, handle) == Status::ok);
  assert(fs.write(handle, padding, 8) == Status::ok);
  assert(fs.close(handle, true) == Status::ok);
  assert(messages.page(0, 8, page) == Status::corrupt && page.count == 0);
  assert(messages.add(makeMessage(), id) == Status::corrupt);
  fs.unmount();
}

void exerciseInterruptions() {
  device.image.fill(0xff);
  device.resetCounters();
  Fixture fs(device);
  fs.format();
  fs.mount();
  records::ContactStore contacts(fs);
  uint32_t id = 0;
  for (uint32_t i = 1; i <= 24; ++i) {
    assert(contacts.add(makeContact("Before"), id) == Status::ok && id == i);
  }
  fs.unmount();
  faultBaseline = device.image;

  Fixture dryRun(device);
  dryRun.mount();
  records::ContactStore dryStore(dryRun);
  device.resetCounters();
  assert(dryStore.update(12, makeContact("After")) == Status::ok);
  const size_t boundaries = device.calls;
  assert(boundaries > 0);
  dryRun.unmount();
  for (size_t cut = 1; cut <= boundaries; ++cut) {
    device.image = faultBaseline;
    device.resetCounters();
    Fixture interrupted(device);
    interrupted.mount();
    records::ContactStore store(interrupted);
    device.cut = cut;
    assert(store.update(12, makeContact("After")) != Status::ok);
    assert(device.failed);

    // Drop volatile filesystem state and mount again after power returns.
    device.resetCounters();
    Fixture reboot(device);
    reboot.mount();
    records::ContactStore recovered(reboot);
    records::Page<contacts::Contact> page;
    for (uint32_t i = 1; i <= 24; ++i) {
      assert(recovered.page(i - 1, 1, page) == Status::ok);
      assert(page.count == 1 && page.entries[0].id == i);
      const char* name = page.entries[0].value.name;
      assert(std::strcmp(name, "Before") == 0 || (i == 12 && std::strcmp(name, "After") == 0));
    }
    assert(recovered.add(makeContact("Retry"), id) == Status::ok && id == 25);
    reboot.unmount();
  }
  std::printf("recovered after interruption at each of %zu program, erase or sync calls\n", boundaries);
}
void exerciseAppendInterruptions() {
  device.image.fill(0xff);
  device.resetCounters();
  Fixture initial(device);
  initial.format();
  initial.mount();
  records::ContactStore baseline(initial);
  uint32_t id = 0;
  for (uint32_t i = 1; i <= 24; ++i) {
    assert(baseline.add(makeContact("Before"), id) == Status::ok && id == i);
  }
  initial.unmount();
  faultBaseline = device.image;

  Fixture dryRun(device);
  dryRun.mount();
  records::ContactStore dryStore(dryRun);
  device.resetCounters();
  assert(dryStore.add(makeContact("Appended"), id) == Status::ok && id == 25);
  const size_t boundaries = device.calls;
  assert(boundaries > 0);
  dryRun.unmount();
  for (size_t cut = 1; cut <= boundaries; ++cut) {
    device.image = faultBaseline;
    device.resetCounters();
    Fixture interrupted(device);
    interrupted.mount();
    records::ContactStore store(interrupted);
    device.cut = cut;
    assert(store.add(makeContact("Appended"), id) != Status::ok && device.failed);

    device.resetCounters();
    Fixture reboot(device);
    reboot.mount();
    records::ContactStore recovered(reboot);
    records::Page<contacts::Contact> page;
    for (uint32_t i = 1; i <= 24; ++i) {
      assert(recovered.page(i - 1, 1, page) == Status::ok && page.count == 1);
      assert(page.entries[0].id == i && std::strcmp(page.entries[0].value.name, "Before") == 0);
    }
    assert(recovered.page(24, 1, page) == Status::ok && page.count <= 1);
    const bool committed = page.count == 1;
    if (committed) {
      assert(page.entries[0].id == 25 && std::strcmp(page.entries[0].value.name, "Appended") == 0);
    }
    assert(recovered.add(makeContact("Retry"), id) == Status::ok);
    assert(id == (committed ? 26u : 25u));
    reboot.unmount();
  }
  std::printf("append recovered after each of %zu program, erase or sync calls\n", boundaries);
}

void qualifyMigration(bool legacySms) {
  legacyNvs.clear();
  contacts::Book book;
  assert(contacts::insert(book, "First", "123") == contacts::ChangeResult::saved);
  assert(contacts::insert(book, "Deleted", "456") == contacts::ChangeResult::saved);
  assert(contacts::insert(book, "Last", "789") == contacts::ChangeResult::saved);
  // Older v1 books can contain a shared number. Preserve both surviving rows.
  std::strcpy(book.entries[2].number, "123");
  assert(contacts::remove(book, 2) == contacts::ChangeResult::saved);
  messages::History history;
  auto sample = makeMessage();
  assert(messages::append(history, sample) == messages::ChangeResult::saved);
  if (legacySms) {
    auto& bytes = legacyNvs[messages::storageKey];
    bytes[0] = 1;
    bytes.resize(bytes.size() - sizeof(sample.deliveryId));
  }
  settings::Values values;
  values.wifi = true;
  values.batterySaver = true;
  values.cellularMessages = true;
  assert(settings::save(values));
  const auto original = legacyNvs;
  legacyWrites = 0;

  device.image.fill(0xff);
  device.resetCounters();
  Fixture setup(device);
  setup.format();
  faultBaseline = device.image;
  Fixture first(device);
  first.mount();
  records::MigrationInfo info;
  device.resetCounters();
  assert(records::migrateLegacy(first, info).status == Status::ok);
  const size_t boundaries = device.calls;
  assert(boundaries > 0);
  first.unmount();

  for (size_t cut = 0; cut <= boundaries; ++cut) {
    device.image = faultBaseline;
    device.resetCounters();
    Fixture initial(device);
    initial.mount();
    device.cut = cut;
    const auto result = records::migrateLegacy(initial, info);
    if (cut) {
      assert(device.failed && result.status != Status::ok);
    } else {
      assert(result.status == Status::ok && !result.alreadyCommitted);
      initial.unmount();
    }
    // Retry from flash with fresh filesystem and migration state.
    device.resetCounters();
    Fixture reboot(device);
    reboot.mount();
    assert(records::migrateLegacy(reboot, info).status == Status::ok);
    assert(records::migrateLegacy(reboot, info).alreadyCommitted);
    assert(info.contactCount == 2 && info.messageCount == 1);
    assert(info.preferences.wifi && !info.preferences.bluetooth);
    assert(info.preferences.batterySaver && info.preferences.cellularMessages);

    records::ContactStore copiedContacts(reboot);
    records::Page<contacts::Contact> contactsPage;
    assert(copiedContacts.page(0, 8, contactsPage) == Status::ok && contactsPage.count == 2);
    assert(contactsPage.entries[0].id == 1 && contactsPage.entries[1].id == 3);
    assert(!std::strcmp(contactsPage.entries[0].value.number, "123") &&
           !std::strcmp(contactsPage.entries[1].value.number, "123"));
    uint32_t id = 0;
    assert(copiedContacts.add(makeContact("Newer"), id) == Status::ok && id == 4);
    assert(records::migrateLegacy(reboot, info).alreadyCommitted);
    assert(copiedContacts.page(3, 1, contactsPage) == Status::ok && contactsPage.next == 4);

    records::MessageStore copiedMessages(reboot);
    records::Page<messages::Message> smsPage;
    assert(copiedMessages.page(0, 8, smsPage) == Status::ok && smsPage.count == 1);
    assert(smsPage.entries[0].value.deliveryId == (legacySms ? 0 : sample.deliveryId));
    assert(smsPage.entries[0].value.unixSeconds == sample.unixSeconds);
    assert(smsPage.entries[0].value.direction == sample.direction);
    assert(smsPage.entries[0].value.status == sample.status);
    reboot.remove("messages.rec");
    assert(records::migrateLegacy(reboot, info).status == Status::corrupt);
    reboot.unmount();
    assert(legacyWrites == 0 && legacyNvs == original);
  }

  device.image = faultBaseline;
  device.resetCounters();
  Fixture invalid(device);
  invalid.mount();
  legacyNvs[messages::storageKey][0] = 99;
  const auto rejected = records::migrateLegacy(invalid, info);
  assert(rejected.status == Status::corrupt && rejected.stage == records::MigrationStage::legacyMessages);
  assert(records::readMigration(invalid, info) == Status::missing);
  records::ContactStore conflicting(invalid);
  uint32_t id = 0;
  assert(conflicting.add(makeContact("Different"), id) == Status::ok);
  legacyNvs = original;
  const auto conflict = records::migrateLegacy(invalid, info);
  assert(conflict.status == Status::conflict && conflict.stage == records::MigrationStage::contacts);
  assert(records::readMigration(invalid, info) == Status::missing);
  invalid.unmount();
  std::printf("legacy SMS v%d: migration recovered at %zu fault points with unchanged V1 blobs\n",
              legacySms ? 1 : 2, boundaries);
}

void exerciseInbox() {
  device.image.fill(0xff);
  device.resetCounters();
  Fixture initial(device);
  initial.format();
  initial.mount();
  records::MessageStore store(initial);
  records::Inbox inbox(store);
  auto legacy = makeMessage();
  legacy.deliveryId = 0;
  uint32_t id = 0;
  assert(store.add(legacy, id) == Status::ok && id == 1);
  auto received = makeMessage();
  bool duplicate = true;
  assert(inbox.receive(received, id, duplicate) == Status::ok && id == 2 && !duplicate);
  assert(inbox.receive(received, id, duplicate) == Status::ok && id == 2 && duplicate);
  uint32_t count = 99;
  assert(inbox.unreadCount(count) == Status::ok && count == 1);
  initial.unmount();

  Fixture reboot(device);
  reboot.mount();
  records::MessageStore reopened(reboot);
  records::Inbox saved(reopened);
  assert(saved.unreadCount(count) == Status::ok && count == 1);
  assert(saved.markRead(2) == Status::ok);
  assert(saved.markRead(2) == Status::ok);
  assert(saved.receive(received, id, duplicate) == Status::ok && duplicate);
  assert(saved.unreadCount(count) == Status::ok && count == 0);
  received.deliveryId++;
  assert(saved.receive(received, id, duplicate) == Status::ok && id == 3 && !duplicate);
  assert(reopened.remove(id) == Status::ok);
  assert(saved.unreadCount(count) == Status::ok && count == 0);
  assert(saved.markRead(3) == Status::missing);
  reboot.unmount();
}

void exerciseOutgoing() {
  device.image.fill(0xff);
  device.resetCounters();
  Fixture initial(device);
  initial.format();
  initial.mount();
  records::MessageStore store(initial);
  records::Inbox inbox(store);
  auto outgoing = makeMessage();
  outgoing.direction = messages::Direction::outgoing;
  outgoing.status = messages::Status::queued;
  uint32_t id = 0;
  assert(inbox.prepareSend(outgoing, id) == Status::ok && id == 1);
  initial.unmount();

  Fixture reboot(device);
  reboot.mount();
  records::MessageStore reopened(reboot);
  records::Inbox saved(reopened);
  records::Page<messages::Message> page;
  assert(reopened.page(0, 1, page) == Status::ok && page.count == 1);
  assert(page.entries[0].value.status == messages::Status::uncertain);
  assert(saved.resolveSend(id, messages::Status::sent) == Status::ok);
  assert(saved.resolveSend(id, messages::Status::sent) == Status::ok);
  assert(saved.resolveSend(id, messages::Status::failed) == Status::conflict);
  assert(saved.resolveSend(id + 1, messages::Status::sent) == Status::missing);
  reboot.unmount();

  Fixture finalMount(device);
  finalMount.mount();
  records::MessageStore finalStore(finalMount);
  assert(finalStore.page(0, 1, page) == Status::ok);
  assert(page.entries[0].value.status == messages::Status::sent);
  finalMount.unmount();
}

void exerciseSmsService() {
  using messages::SmsService;
  static unsigned submitted = 0;
  const messages::SmsTransport transport{[](const char*) {}, [](const char*) { ++submitted; }, [] {}};
  auto configure = [](SmsService& sms) {
    sms.poll(1, true, true);
    sms.line("+CPMS: \"ME\",0,180,\"ME\",0,180,\"ME\",0,180", 1);
    sms.line("OK", 1);
    sms.line("+CMGF: 1", 1);
    sms.line("OK", 1);
    sms.line("+CNMI: 0,0,0,0,0", 1);
    sms.line("OK", 1);
    sms.line("OK", 1);
    sms.line("OK", 1);
    assert(sms.ready());
  };
  auto delivery = [](SmsService& sms, unsigned now) {
    sms.line("+CMTI: \"ME\",7", now);
    sms.poll(now, true, true);
    sms.line("+CMGR: 0,,24", now);
    sms.line("00040B912120550501F100006221412143652205E8329BFD06", now);
    sms.line("OK", now);
  };

  device.image.fill(0xff);
  device.resetCounters();
  Fixture first(device);
  first.format();
  first.mount();
  records::MessageStore store(first);
  records::Tombstones tombstones(first);
  records::LittleFsSmsRecords records(store, &tombstones);
  SmsService sms(records, transport, true);
  configure(sms);
  assert(sms.requestSend("+12025550101", "hello"));
  sms.poll(2, true, true);
  sms.prompt(2);
  assert(submitted == 1);
  sms.modemStopped();
  assert(sms.sendResult() == messages::SendResult::uncertain);
  configure(sms);
  delivery(sms, 10);
  assert(sms.received() == 1);
  records::Page<messages::Message> beforeDelete;
  assert(store.page(0, 8, beforeDelete) == Status::ok && beforeDelete.count == 2);
  assert(records.removeIncoming(beforeDelete.entries[1].id) == messages::ChangeResult::saved);
  delivery(sms, 12);
  assert(sms.received() == 1 && sms.duplicates() == 1);
  first.unmount();

  Fixture reboot(device);
  reboot.mount();
  records::MessageStore reopened(reboot);
  records::Tombstones savedTombstones(reboot);
  records::LittleFsSmsRecords persisted(reopened, &savedTombstones);
  SmsService recovered(persisted, transport, true);
  configure(recovered);
  delivery(recovered, 11);
  assert(recovered.received() == 0 && recovered.duplicates() == 1);
  assert(submitted == 1);
  records::Page<messages::Message> page;
  assert(reopened.page(0, 8, page) == Status::ok && page.count == 1);
  assert(page.entries[0].value.status == messages::Status::uncertain);
  reboot.unmount();
}

void exerciseTombstones() {
  device.image.fill(0xff);
  device.resetCounters();
  Fixture initial(device);
  initial.format();
  initial.mount();
  records::MessageStore store(initial);
  records::Tombstones tombstones(initial);
  records::Inbox inbox(store, &tombstones);
  auto received = makeMessage();
  uint32_t id = 0;
  bool duplicate = true;
  assert(inbox.receive(received, id, duplicate) == Status::ok && id == 1 && !duplicate);

  // Deleting the message retains its identity.
  assert(inbox.removeIncoming(id) == Status::ok);
  uint32_t retained = 0;
  assert(tombstones.count(retained) == Status::ok && retained == 1);

  // A re-indication of the deleted identity is dropped, not recreated.
  bool present = false;
  assert(tombstones.contains(received.deliveryId, present) == Status::ok && present);
  auto again = received;
  assert(inbox.receive(again, id, duplicate) == Status::ok && duplicate && id == 0);
  records::Page<messages::Message> page;
  assert(store.page(0, 8, page) == Status::ok && page.count == 0);

  // A genuinely new identity is still accepted.
  auto fresh = received;
  fresh.deliveryId++;
  assert(inbox.receive(fresh, id, duplicate) == Status::ok && id == 2 && !duplicate);
  initial.unmount();

  // The tombstone survives remount and still blocks the old identity.
  Fixture reboot(device);
  reboot.mount();
  records::MessageStore reopened(reboot);
  records::Tombstones savedTombstones(reboot);
  records::Inbox savedInbox(reopened, &savedTombstones);
  retained = 0;
  assert(savedTombstones.count(retained) == Status::ok && retained == 1);
  assert(savedTombstones.contains(received.deliveryId, present) == Status::ok && present);
  auto replay = received;
  assert(savedInbox.receive(replay, id, duplicate) == Status::ok && duplicate && id == 0);
  assert(reopened.page(0, 8, page) == Status::ok && page.count == 1);
  assert(page.entries[0].value.deliveryId == fresh.deliveryId);
  reboot.appendByte(records::Tombstones::committed(), 0);
  assert(savedTombstones.contains(received.deliveryId, present) == Status::corrupt);
  assert(savedInbox.removeIncoming(page.entries[0].id) == Status::corrupt);
  assert(reopened.page(0, 8, page) == Status::ok && page.count == 1);
  reboot.unmount();

  // Keep the persistent set bounded and evict only its oldest identities.
  device.image.fill(0xff);
  device.resetCounters();
  Fixture boundedDevice(device);
  boundedDevice.format();
  boundedDevice.mount();
  records::Tombstones bounded(boundedDevice);
  for (uint64_t identity = 1; identity <= records::Tombstones::limit + 1; ++identity) {
    assert(bounded.add(identity) == Status::ok);
  }
  assert(bounded.count(retained) == Status::ok && retained == records::Tombstones::limit);
  assert(bounded.contains(1, present) == Status::ok && !present);
  assert(bounded.contains(2, present) == Status::ok && present);
  assert(bounded.contains(records::Tombstones::limit + 1, present) == Status::ok && present);
  boundedDevice.unmount();

  // Outgoing records and the unknown zero identity carry no tombstone.
  device.image.fill(0xff);
  device.resetCounters();
  Fixture outgoingDevice(device);
  outgoingDevice.format();
  outgoingDevice.mount();
  records::MessageStore outgoingStore(outgoingDevice);
  records::Tombstones outgoingTombstones(outgoingDevice);
  records::Inbox outgoingInbox(outgoingStore, &outgoingTombstones);
  auto outgoing = makeMessage();
  outgoing.direction = messages::Direction::outgoing;
  outgoing.status = messages::Status::queued;
  assert(outgoingInbox.prepareSend(outgoing, id) == Status::ok && id == 1);
  assert(outgoingInbox.removeIncoming(id) == Status::invalid);
  retained = 99;
  assert(outgoingTombstones.count(retained) == Status::ok && retained == 0);
  outgoingDevice.unmount();
  std::printf("tombstones: delete blocks re-indication, new identity accepted, survives remount\n");
}

}

// The production readers use this synthetic NVS fixture on the host.
namespace storage {
ReadResult read(const char* key, void* bytes, size_t& size) {
  const auto item = legacyNvs.find(key);
  if (item == legacyNvs.end()) return ReadResult::missing;
  if (size < item->second.size()) return ReadResult::error;
  size = item->second.size();
  std::memcpy(bytes, item->second.data(), size);
  return ReadResult::ok;
}

bool write(const char* key, const void* bytes, size_t size) {
  ++legacyWrites;
  const auto* start = static_cast<const uint8_t*>(bytes);
  legacyNvs[key].assign(start, start + size);
  return true;
}
}

int main() {
  exerciseCapacity();
  exerciseFullAndCorrupt();
  exerciseInterruptions();
  exerciseAppendInterruptions();
  qualifyMigration(true);
  qualifyMigration(false);
  exerciseInbox();
  exerciseOutgoing();
  exerciseSmsService();
  exerciseTombstones();
}
