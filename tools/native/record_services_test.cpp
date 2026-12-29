#include "records/store.h"
#include "records/sms_records.h"
#include "records/tombstones.h"
#ifdef ATLAS_PRIVATE_FILES
#include "platforms/linux/private_files.h"
namespace records { using FixtureFiles = hoststorage::PrivateFiles; }
#else
#include "platforms/common/posix/record_files.h"
namespace records { using FixtureFiles = LittleFsFiles; }
#endif

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <unistd.h>
#include <vector>

namespace {
void show(records::Files& files, const char* name) {
  int handle = -1;
  assert(files.open(name, false, handle) == records::Status::ok);
  std::cout << name << ' ';
  uint8_t buffer[128];
  size_t received = 0;
  do {
    assert(files.read(handle, buffer, sizeof(buffer), received) == records::Status::ok);
    for (size_t i = 0; i < received; ++i)
      std::cout << std::hex << std::setfill('0') << std::setw(2) << unsigned(buffer[i]);
  } while (received != 0);
  assert(files.close(handle, false) == records::Status::ok);
  std::cout << '\n';
}
}
int main() {
  using records::Status;
  char directory[] = "/tmp/atlas-records-XXXXXX";
  assert(mkdtemp(directory));
  char resolved[4096]; assert(realpath(directory, resolved));
  records::FixtureFiles files(resolved);
  records::ContactStore contacts(files);
  contacts::Contact person;
  std::strcpy(person.name, "Ada Example");
  std::strcpy(person.number, "+12025550101");
  uint32_t id = 0;
  assert(contacts.add(person, id) == Status::ok && id == 1);
  records::CallStore calls(files);
  cellular::CallRecord call;
  std::strcpy(call.address, person.number);
  call.unixStart = 1797256800;
  call.unixEnd = call.unixStart + 65;
  call.durationSeconds = 65;
  call.direction = cellular::CallDirection::incoming;
  call.outcome = cellular::CallOutcome::completed;
  assert(calls.add(call, id) == Status::ok && id == 1);

  records::MessageStore messages(files);
  records::Tombstones tombstones(files);
  records::Inbox inbox(messages, &tombstones);
  messages::Message incoming;
  std::strcpy(incoming.address, person.number);
  std::strcpy(incoming.body, "Incoming fixture");
  incoming.deliveryId = 1;
  bool duplicate = false;
  assert(inbox.receive(incoming, id, duplicate) == Status::ok && !duplicate && id == 1);
  assert(inbox.receive(incoming, id, duplicate) == Status::ok && duplicate && id == 1);
  assert(inbox.removeIncoming(1) == Status::ok);
  assert(inbox.receive(incoming, id, duplicate) == Status::ok && duplicate && id == 0);
  incoming.deliveryId = 66;
  assert(inbox.receive(incoming, id, duplicate) == Status::ok && !duplicate && id == 2);
  assert(inbox.markRead(2) == Status::ok);

  records::LittleFsSmsRecords adapter(messages, &tombstones);
  messages::SmsRecords& port = adapter;
  messages::Message outgoing;
  outgoing.direction = messages::Direction::outgoing;
  outgoing.status = messages::Status::queued;
  std::strcpy(outgoing.address, person.number);
  std::strcpy(outgoing.body, "Outgoing fixture");
  assert(port.prepare(outgoing, id) == messages::ChangeResult::saved && id == 3);
  records::MessageStore reopened(files);
  records::Page<messages::Message> page;
  assert(reopened.page(2, 1, page) == Status::ok && page.count == 1);
  assert(page.entries[0].value.status == messages::Status::uncertain);
  assert(port.resolve(3, messages::Status::uncertain) == messages::ChangeResult::saved);
  assert(port.resolve(3, messages::Status::sent) == messages::ChangeResult::saved);
  assert(port.resolve(3, messages::Status::sent) == messages::ChangeResult::saved);
  assert(port.resolve(3, messages::Status::failed) == messages::ChangeResult::writeFailed);

  for (uint64_t identity = 2; identity <= 65; ++identity) assert(tombstones.add(identity) == Status::ok);
  uint32_t count = 0;
  bool present = true;
  assert(tombstones.count(count) == Status::ok && count == 64);
  assert(tombstones.contains(1, present) == Status::ok && !present);
  assert(tombstones.contains(2, present) == Status::ok && present);
  assert(tombstones.add(2) == Status::ok && tombstones.add(0) == Status::ok);
  assert(tombstones.count(count) == Status::ok && count == 64);
  records::Tombstones reloaded(files);
  assert(reloaded.contains(65, present) == Status::ok && present);
  show(files, "contacts.rec");
  show(files, "messages.rec");
  show(files, "calls.rec");
  show(files, "tombstones.rec");
  for (const char* name : {"contacts.rec", "messages.rec", "calls.rec", "tombstones.rec"}) files.discard(name);
  assert(rmdir(directory) == 0);
}
