#include "../src/messages/sms_service.h"
#include "../src/os/hal/blob_store.h"
#include "../src/shell/shell.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
constexpr char kPeer[] = "+12025550101";
constexpr char kHello[] = "00040B912120550501F100006221412143652205E8329BFD06";
std::vector<uint8_t> stored;
bool failWrite = false;
char lastCommand[48];
char lastPdu[2 * messages::maxPduBytes + 1];
unsigned transmitted = 0;
unsigned restarts = 0;
unsigned commands = 0;

void command(const char* text) { ++commands; std::strcpy(lastCommand, text); }
void submit(const char* hex) { std::strcpy(lastPdu, hex); ++transmitted; }
void restart() { ++restarts; }
void expect(const char* text) { assert(std::strcmp(lastCommand, text) == 0); }

void configure(messages::SmsService& sms, uint32_t now) {
  sms.poll(now, true, true);
  expect("AT+CPMS?");
  sms.line("+CPMS: \"ME\",0,180,\"ME\",0,180,\"ME\",0,180", now);
  sms.line("OK", now);
  expect("AT+CMGF?");
  sms.line("+CMGF: 1", now);
  sms.line("OK", now);
  expect("AT+CNMI?");
  sms.line("+CNMI: 0,0,0,0,0", now);
  sms.line("OK", now);
  expect("AT+CMGF=0");
  sms.line("OK", now);
  expect("AT+CNMI=2,1,0,0,0");
  sms.line("OK", now);
  assert(sms.ready());
}

void delivery(messages::SmsService& sms, uint32_t now) {
  sms.line("+CMTI: \"ME\",7", now);
  sms.line("+CMTI: \"ME\",7", now);
  sms.poll(now, true, true);
  expect("AT+CMGR=7");
  sms.line("+CMGR: 0,,24", now);
  sms.line(kHello, now);
  sms.line("OK", now);
}

void testCodec() {
  messages::SubmitPdu pdu;
  assert(messages::encodeSubmit(kPeer, "hello", pdu));
  assert(pdu.tpduLength == 18);
  assert(std::strcmp(pdu.hex, "0001000B912120550501F1000005E8329BFD06") == 0);
  assert(!messages::encodeSubmit("+1", "hello", pdu));
  assert(!messages::encodeSubmit("+1202\r5510101", "hello", pdu));
  assert(!messages::encodeSubmit(kPeer, " ", pdu));
  assert(messages::septetCount("test {}") == 9);
  char full[162]{};
  std::memset(full, 'a', 160);
  assert(messages::encodeSubmit(kPeer, full, pdu));
  full[160] = 'a';
  assert(!messages::encodeSubmit(kPeer, full, pdu));
  messages::Message decoded;
  assert(messages::decodeDelivery(kHello, 24, decoded));
  assert(std::strcmp(decoded.address, kPeer) == 0);
  assert(std::strcmp(decoded.body, "hello") == 0);
  assert(decoded.unixSeconds == 1797231896 && decoded.deliveryId != 0);
  const auto id = decoded.deliveryId;
  assert(messages::decodeDelivery(kHello, 24, decoded) && decoded.deliveryId == id);
  assert(messages::decodeDelivery("00040B912120550501F1000862214121436522022713", 21, decoded));
  assert(std::strcmp(decoded.body, "\xe2\x9c\x93") == 0);
  assert(!messages::decodeDelivery("00440B912120550501F100006221412143652205E8329BFD06",
                                  24, decoded));
  assert(!messages::decodeDelivery(kHello, 23, decoded));
  assert(!messages::decodeDelivery("00040B912120550501F100006221412143652205E8329BFZ06",
                                  24, decoded));
}

void testService() {
  using namespace messages;
  History history;
  SmsService sms(history, "fixture", {command, submit, restart});
  assert(!sms.setPeer(kPeer, "2025550102"));
  assert(sms.setPeer(kPeer, "2025550101"));
  configure(sms, 1);
  assert(!sms.requestSend("+12025550102", "hello"));
  failWrite = true;
  assert(!sms.requestSend(kPeer, "hello") && history.count == 0 && transmitted == 0);
  failWrite = false;

  assert(sms.requestSend(kPeer, "hello"));
  assert(history.entries[0].status == Status::uncertain);
  sms.poll(2, true, true);
  expect("AT+CMGS=18");
  assert(transmitted == 0 && sms.waitingForPrompt());
  sms.prompt(2);
  assert(transmitted == 1);
  sms.line("+CMGS: 1", 3);
  sms.line("OK", 3);
  assert(sms.sendResult() == SendResult::sent && history.entries[0].status == Status::sent);
  assert(sms.requestSend(kPeer, "another test"));
  sms.poll(4, true, true);
  sms.line("+CMS ERROR: 500", 4);
  assert(sms.sendResult() == SendResult::failed && transmitted == 1);

  failWrite = true;
  delivery(sms, 5);
  assert(sms.receiveResult() == ChangeResult::writeFailed && sms.received() == 0);
  failWrite = false;
  delivery(sms, 6);
  assert(sms.received() == 1 && sms.duplicates() == 0);
  delivery(sms, 7);
  assert(sms.received() == 1 && sms.duplicates() == 1);
  sms.modemStopped();
  assert(!sms.ready() && !sms.active());
  sms.poll(8, true, false);
  expect("AT+CMGF=0");
  sms.line("OK", 8);
  sms.line("OK", 8);
  sms.poll(9, true, true);
  assert(sms.ready());
  assert(transmitted == 1);
  History reopened;
  assert(load(reopened, "fixture") == LoadResult::ready && reopened.count == 3);
  SmsService afterReset(reopened, "fixture", {command, submit, restart});
  assert(afterReset.setPeer(kPeer));
  // checkInbox is not set yet, so no scan is pending for the fresh service.
  configure(afterReset, 1);
  delivery(afterReset, 8);
  assert(reopened.count == 3 && afterReset.duplicates() == 1);
  assert(afterReset.requestSend(kPeer, "timeout"));
  afterReset.poll(9, true, true);
  afterReset.prompt(9);
  afterReset.poll(45009, true, true);
  assert(restarts == 1 && afterReset.sendResult() == SendResult::uncertain && transmitted == 2);
  afterReset.poll(48010, true, true);
  expect("AT+CMGF=0");
  afterReset.line("OK", 48010);
  afterReset.line("OK", 48010);
  afterReset.poll(48011, true, true);
  assert(transmitted == 2);
  assert(load(history, "fixture") == LoadResult::ready && history.entries[3].status == Status::uncertain);

  sms.restoreSettings();
  sms.poll(50000, true, true);
  expect("AT+CNMI=0,0,0,0,0");
  sms.line("OK", 50000);
  expect("AT+CMGF=1");
  sms.line("OK", 50000);
  assert(sms.restoreResult() == 2);

  // A finished restore must not leave the service inert. The same instance
  // has to reconfigure after a later restart instead of staying blocked
  // behind a restore that already completed.
  sms.modemStopped();
  const unsigned beforeRestart = commands;
  configure(sms, 60000);
  assert(commands > beforeRestart && sms.ready());
}

void testProductionService() {
  using namespace messages;
  History history;
  SmsService sms(history, "production-fixture", {command, submit, restart}, true, true);
  configure(sms, 100);
  assert(!sms.requestSend("12", "hello"));
  failWrite = true;
  assert(!sms.requestSend("+12025550102", "hello") && history.count == 0);
  failWrite = false;
  assert(sms.requestSend("+12025550102", "hello"));
  sms.poll(101, true, true);
  sms.line("+CMS ERROR: 500", 102);
  assert(sms.sendResult() == SendResult::failed && history.entries[0].status == Status::failed);
  delivery(sms, 103);
  assert(history.count == 2 && sms.received() == 1);
  sms.poll(12101, true, true);
  expect("AT+CMGL=4");
  sms.line("+CMGL: 7,0,,24", 12102);
  sms.line(kHello, 12102);
  sms.line("OK", 12102);
  expect("AT+CPMS=\"SM\"");
  sms.line("OK", 12103);
  expect("AT+CMGL=4");
  sms.line("+CMGL: 1,0,,24", 12104);
  sms.line(kHello, 12104);
  sms.line("+CMGL: 2,0,,24", 12104);
  sms.line("00040B912120550501F100006221412143752205E8329BFD06", 12104);
  sms.line("OK", 12104);
  expect("AT+CPMS=\"ME\"");
  sms.line("OK", 12105);
  assert(history.count == 3 && sms.received() == 2 &&
         sms.duplicates() == 2 && sms.inboxChecks() == 1);
}

void testLegacyHistory() {
  using namespace messages;
  stored.clear();
  History history;
  Message message;
  std::strcpy(message.address, "EXAMPLE");
  std::strcpy(message.body, "version one");
  assert(append(history, message, "fixture") == ChangeResult::saved);
  // Version 1 used the same record prefix without the delivery ID.
  stored[0] = 1;
  stored.resize(stored.size() - 8);
  History reopened;
  assert(load(reopened, "fixture") == LoadResult::ready && reopened.count == 1);
  assert(reopened.entries[0].deliveryId == 0);
  assert(std::strcmp(reopened.entries[0].body, "version one") == 0);
  assert(append(reopened, message, "fixture") == ChangeResult::saved);
  assert(stored[0] == 2);
  assert(load(history, "fixture") == LoadResult::ready && history.count == 2);
}

void testSleepReconciliation() {
  using namespace messages;
  // The approved sleep contract: the modem powers down for the sleep
  // interval and the wake reconciliation must not duplicate history.
  stored.clear();
  History history;
  SmsService sms(history, "sleep-fixture", {command, submit, restart});
  assert(sms.setPeer(kPeer, "2025550101"));
  configure(sms, 1);
  delivery(sms, 10);
  assert(sms.received() == 1 && history.count == 1);
  const uint64_t since = 1797231896;
  sms.checkInbox(since, 11);
  assert(sms.inboxCheckScheduled());
  // Simulate the sleep cycle: the session powers the modem down and the
  // service loses registration while the session is stopped.
  sms.modemStopped();
  assert(!sms.ready() && !sms.active());
  sms.poll(12, false, false);
  // After wake the session re-registers. The queued read fails, the
  // service reconfigures, and the re-armed inbox scan deduplicates the
  // replayed record.
  sms.poll(30000, true, true);
  expect("AT+CMGF=0");
  sms.line("OK", 30000);
  expect("AT+CNMI=2,1,0,0,0");
  sms.line("OK", 30000);
  sms.poll(42001, true, true);
  expect("AT+CMGL=4");
  sms.line("+CMGL: 7,0,,24", 42002);
  sms.line(kHello, 42002);
  sms.line("OK", 42002);
  assert(sms.received() == 1 && sms.duplicates() == 1 && history.count == 1);
  // A fresh service after the wake reads the retained history. It has no
  // inbox window of its own, so no scan is scheduled until the owner
  // arms one; the armed scan must deduplicate the replayed record.
  History reopened;
  assert(load(reopened, "sleep-fixture") == LoadResult::ready && reopened.count == 1);
  SmsService afterWake(reopened, "sleep-fixture", {command, submit, restart});
  assert(afterWake.setPeer(kPeer, "2025550101"));
  configure(afterWake, 2);
  assert(!afterWake.inboxCheckScheduled());
  afterWake.checkInbox(since, 14);
  afterWake.poll(30000, true, true);
  expect("AT+CMGL=4");
  afterWake.line("+CMGL: 7,0,,24", 30001);
  afterWake.line(kHello, 30001);
  afterWake.line("OK", 30001);
  assert(afterWake.received() == 0 && afterWake.duplicates() == 1 && reopened.count == 1);
}

void testHistoryScreen() {
  using namespace shell;
  State state;
  assert(tap(state, 25, firstRowY + 2));
  assert(!key(state, '\n') && state.page == Page::app);
  assert(key(state, '\b') && state.page == Page::home);
  assert(key(state, '\n') && state.page == Page::app);
  state.historyResult = messages::LoadResult::error;
  assert(!tap(state, 25, firstRowY + 2));
  messages::History history;
  history.count = 6;
  for (size_t i = 0; i < history.count; ++i) {
    std::strcpy(history.entries[i].address, "5550");
    history.entries[i].address[3] += i;
  }
  std::strcpy(history.entries[0].body, "a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\nl\nm");
  std::strcpy(history.entries[5].body, "newest");
  state.history = &history;
  state.historyResult = messages::LoadResult::ready;
  refreshLegacy(state);
  assert(key(state, '\n') && state.page == Page::conversation);
  assert(std::strcmp(messageAt(state, 0).body, "newest") == 0);
  assert(key(state, '\b') && state.page == Page::app);
  assert(tap(state, 170, contactsNavTop + 4));
  assert(tap(state, 25, firstRowY + 47) && state.page == Page::conversation);
  assert(key(state, '\n') && state.page == Page::messageDetail);
  assert(!std::strcmp(messageAt(state, 0).address, "5550"));
  assert(messageOffset(history.entries[0].body, 1) == 24);
  assert(tap(state, 170, contactsNavTop + 4) && state.messagePage == 1);
  assert(!key(state, 's'));
  assert(key(state, 'w') && state.messagePage == 0);
  assert(key(state, '\b') && state.page == Page::conversation);
  assert(key(state, '\b') && state.page == Page::app);
  assert(key(state, '\b') && state.page == Page::home);
}
}

storage::ReadResult storage::read(const char*, void* data, size_t& size) {
  if (stored.empty()) return storage::ReadResult::missing;
  if (stored.size() > size) return storage::ReadResult::error;
  size = stored.size();
  std::memcpy(data, stored.data(), size);
  return storage::ReadResult::ok;
}

bool storage::write(const char*, const void* data, size_t size) {
  if (failWrite) return false;
  const auto* bytes = static_cast<const uint8_t*>(data);
  stored.assign(bytes, bytes + size);
  return true;
}

int main() {
  testCodec();
  testService();
  testLegacyHistory();
  testSleepReconciliation();
  testHistoryScreen();
  testProductionService();
}
