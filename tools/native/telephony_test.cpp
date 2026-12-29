#include "apps/telephony.h"
#include "headless/fixture_storage.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
#include <utility>
#include "offline_telephony.h"

namespace {
struct Outcomes {
  unsigned notices = 0, saved = 0, refreshes = 0, reports = 0;
  messages::SendResult result = messages::SendResult::idle;
  unsigned notifications() const { return notices; }
  unsigned received() const { return saved; }
  unsigned inboxChecks() const { return 0; }
  unsigned inboxRecords() const { return 0; }
  unsigned decoded() const { return 0; }
  unsigned duplicates() const { return 0; }
  messages::SendResult sendResult() const { return result; }
  messages::ChangeResult receiveResult() const { return messages::ChangeResult::missing; }
  template<class... Args> void printf(const char*, Args...) { ++reports; }
};

struct Product {
  static Outcomes& smsService() { static Outcomes outcomes; return outcomes; }
  static Outcomes& serial() { return smsService(); }
  static shell::State& state() { static shell::State state; return state; }
  static records::Status refreshSmsHistory(bool rebuild) {
    assert(rebuild);
    ++smsService().refreshes;
    return records::Status::io;
  }
};

void outcomes() {
  auto& sms = Product::smsService();
  Product::state().page = shell::Page::messageDetail;
  Product::state().selection = shell::messagesApp;
  bool changed = false;
  auto reconcile = [&](messages::SendResult before) {
    apps::reconcileSms<Product>(0,before,messages::ChangeResult::missing,changed);
  };
  ++sms.notices;
  reconcile(sms.result);
  assert(sms.reports == 1 && !sms.refreshes && !changed);
  sms.result = messages::SendResult::uncertain;
  reconcile(messages::SendResult::pending);
  assert(sms.reports == 3 && sms.refreshes == 1 && changed);
  changed = false;
  reconcile(sms.result);
  assert(sms.refreshes == 1 && !changed);
  ++sms.saved;
  reconcile(sms.result);
  assert(sms.refreshes == 2 && changed);
}
}

// Earlier firmware allowed duplicates. Construct those rows directly so
// these fixtures do not depend on the current save policy.
static void legacyContact(contacts::Book& book, const char* name, const char* number) {
  auto& entry = book.entries[book.count++];
  entry.id = book.nextId++;
  std::strcpy(entry.name, name);
  std::strcpy(entry.number, number);
}

static void repeatedContacts() {
  // Reproduce a +91 call with multiple rows from the actual Contacts codec.
  contacts::Book book;
  constexpr char key[] = "repeat_contacts";
  legacyContact(book, "Mira Rao", "9876500123");
  legacyContact(book, "Mira Rao", "9876500123");
  legacyContact(book, "Remove", "123");
  assert(contacts::remove(book, 3, key) == contacts::ChangeResult::saved);
  shell::State s;
  s.contactsResult = contacts::load(s.contactBook, key);
  assert(s.contactsResult == contacts::LoadResult::ready && s.contactBook.count == 2);
  cellular::CallStateService service;
  auto receive = [&](const char* line) {
    apps::observeVoice(s, service, cellular::classifyVoice(line), nullptr, [] {},
        [](cellular::CallState) {}, [](const cellular::CallRecord&) {}, [](bool) {});
  };
  receive("RING");
  receive("+CLIP: \"+919876500123\",145,,,,0");
  assert(shell::callerName(s) && !std::strcmp(shell::callerName(s), "Mira Rao"));
  receive("+CLCC: 1,1,0,0,0,\"+919876500123\",145");
  assert(shell::callerName(s) && !std::strcmp(shell::callerName(s), "Mira Rao"));
  receive("NO CARRIER");
  assert(!shell::callerName(s));
  legacyContact(s.contactBook, "Mira Rao", "+919876500123");
  legacyContact(s.contactBook, "Mira Rao", "919876500123");
  receive("+CLCC: 2,1,4,0,0,\"+919876500123\",145");
  assert(shell::callerName(s) && !std::strcmp(shell::callerName(s), "Mira Rao"));
  assert(!std::strcmp(s.phone.peer(), "+919876500123") && s.contactBook.count == 4);
  receive("+CLIP: \"\",128,,,,1");
  assert(!shell::callerName(s) && s.phone.withheld());
}

static void callerNumberFormats() {
  // Save a local contact and reload it into a fresh Home screen.
  contacts::Book saved;
  assert(contacts::insert(saved, "Mira Rao", "9876500123") == contacts::ChangeResult::saved);
  shell::State s;
  s.contactsResult = contacts::load(s.contactBook);
  assert(s.contactsResult == contacts::LoadResult::ready);
  cellular::CallStateService calls;
  auto receive = [&](const char* line) {
    apps::observeVoice(s, calls, cellular::classifyVoice(line), nullptr, [] {},
        [](cellular::CallState) {}, [](const cellular::CallRecord&) {}, [](bool) {});
  };
  auto mira = [&] {
    const char* name = shell::callerName(s);
    return name && !std::strcmp(name, "Mira Rao");
  };
  receive("RING");
  assert(!shell::callerName(s));
  receive("+CLIP: \"919876500123\",145,,,,0");
  assert(!std::strcmp(s.phone.peer(), "+919876500123"));
  assert(mira());
  receive("+CLCC: 1,1,4,0,0,\"919876500123\",129");
  assert(mira());
  receive("+CLCC: 1,1,0,0,0,\"+919876500123\",145");
  assert(mira());
  receive("NO CARRIER");
  assert(!shell::callerName(s));

  const char* variants[] = {"9876500123", "09876500123", "919876500123",
                            "+919876500123", "00919876500123"};
  s.phone.setRing();
  for (const auto* local : variants) {
    std::strcpy(s.contactBook.entries[0].number, local);
    for (const auto* incoming : variants) {
      s.phone.updatePeer(incoming, false);
      assert(mira());
    }
    s.phone.updatePeer("+91 98765-00123", false);
    assert(mira());
    for (const auto* unrelated : {"+449876500123", "+19876500123", "6500123",
                                  "19876500123", "+919876500124", "+9198765001234"}) {
      s.phone.updatePeer(unrelated, false);
      assert(!shell::callerName(s));
    }
  }
  // Two different people saved in different formats must never be guessed.
  s.phone.updatePeer("+919876500123", false);
  legacyContact(s.contactBook, "Alex", "09876500123");
  assert(!shell::callerName(s));
  // A unique full match takes precedence over both weaker matches.
  legacyContact(s.contactBook, "Dev", "+919876500123");
  assert(shell::callerName(s) && !std::strcmp(shell::callerName(s), "Dev"));
  std::swap(s.contactBook.entries[0], s.contactBook.entries[2]);
  assert(shell::callerName(s) && !std::strcmp(shell::callerName(s), "Dev"));
  assert(!std::strcmp(s.phone.peer(), "+919876500123"));
  s.contactsResult = contacts::LoadResult::error;
  assert(!shell::callerName(s));
  s.contactsResult = contacts::LoadResult::ready;
  s.phone.updatePeer(nullptr, true);
  assert(!shell::callerName(s));
}

static void callFlow() {
  using cellular::PhoneAction;
  using cellular::PhoneOverlay;
  shell::State s;
  cellular::CallStateService calls;
  s.page = shell::Page::composeMessage;
  s.compose.focused = true;
  std::strcpy(s.compose.body, "Keep this draft");
  std::strcpy(s.phone.draft().number, "+12025550101");
  s.contactsResult = contacts::LoadResult::ready;
  s.contactBook.count = 1;
  std::strcpy(s.contactBook.entries[0].name, "Mira Rao");
  std::strcpy(s.contactBook.entries[0].number, "+12025550142");
  unsigned saves = 0, submissions = 0;
  PhoneAction last = PhoneAction::none;
  auto observe = [&](cellular::VoiceObservation observation, const char* number) {
    apps::observeVoice(s, calls, observation, number, [] {}, [](cellular::CallState) {},
        [&](const cellular::CallRecord& record) {
          ++saves;
          if (record.direction == cellular::CallDirection::incoming) assert(!record.address[0]);
        }, [](bool) {});
  };
  bool available = true, error = false;
  auto tick = [&](const char* line, uint32_t now) {
    return apps::pollTelephony(s, {true,true}, now,
        [&](shell::State& screen, uint32_t t) {
          return apps::applyPhone(screen, [&](PhoneAction action, const char*) {
            last = action;
            ++submissions;
            return available;
          }, [](PhoneAction, bool) {}, observe, t);
        },
        [&](apps::Registration, uint32_t) {
          observe(cellular::classifyVoice(line), nullptr);
          return error;
        }, [&] { return s.cellular; }, [](const cellular::Snapshot&, bool) {});
  };
  auto present = [&] { s.phone.presented(s.phone.controlsEpoch()); };
  const char* clip = "+CLIP: \"12025550142\",145,,,,0";
  assert(!tick(clip, 0) && !s.phone.peer()[0]);
  assert(tick("RING", 1) && !s.phone.peer()[0]);
  present();
  assert(tick(clip, 2) && !std::strcmp(shell::callerName(s), "Mira Rao"));
  assert(!tick(clip, 3) && !tick("RING", 4) && s.phone.touchReady());
  assert(!tick("+CLCC: 1,1,4,0,0", 5));
  assert(!tick("+CLCC: 2,1,4,0,0,\"123\",129", 6));
  assert(!std::strcmp(s.phone.peer(), "+12025550142"));
  s.contactBook.count = 2;
  std::strcpy(s.contactBook.entries[1].number, "12025550142");
  std::strcpy(s.contactBook.entries[1].name, "Someone else");
  assert(!shell::callerName(s));
  s.contactBook.count = 1;
  s.contactsResult = contacts::LoadResult::error;
  assert(!shell::callerName(s));
  s.contactsResult = contacts::LoadResult::ready;
  assert(shell::tap(s, 63, 240) && !shell::tap(s, 177, 240));
  assert(tick("OK", 7) && submissions == 1 && last == PhoneAction::answer);
  assert(s.phone.waiting() == PhoneAction::answer);
  present();
  assert(!tick("RING", 8) && !shell::tap(s, 177, 240) && !shell::key(s, '\b'));
  assert(tick("+CLCC: 1,1,0,0,0", 9) && s.phone.waiting() == PhoneAction::none);
  assert(!tick("+CLCC: 2,1,5,0,0,\"456\",129", 10));
  assert(!tick("RING", 11) && !tick("+CLIP: \"123\",129", 12));
  assert(s.phone.overlay() == PhoneOverlay::active && !std::strcmp(shell::callerName(s), "Mira Rao"));
  assert(tick("+CLCC: 1,1,1,0,0", 13));
  assert(!tick("RING", 14) && s.phone.overlay() == PhoneOverlay::held);
  assert(shell::key(s, '\b') && tick("OK", 15) && last == PhoneAction::hangup);
  assert(s.phone.controlsCall() && !shell::key(s, '\b'));
  assert(tick("NO CARRIER", 16) && !s.phone.controlsCall() && saves == 1);
  assert(!s.phone.peer()[0] && !s.phone.missed() && !s.phone.touchReady());
  assert(s.compose.focused && !std::strcmp(s.compose.body, "Keep this draft"));
  assert(!std::strcmp(s.phone.draft().number, "+12025550101"));

  assert(tick("RING", 17));
  assert(tick("+CLCC: 3,1,4,0,0,\"2025550142\",129", 18) && !shell::callerName(s));
  assert(tick("+CLIP: \"\",128,,,,1", 19) && s.phone.withheld() && !s.phone.peer()[0]);
  assert(!tick(clip, 20) && s.phone.withheld());
  present();
  available = false;
  assert(shell::tap(s, 177, 230) && tick("", 21) && last == PhoneAction::reject);
  assert(s.phoneFeedback && s.phone.touchReady());
  available = true;
  assert(shell::key(s, '\n') && tick("", 22));
  error = true;
  assert(tick("ERROR", 23) && s.phoneFeedback && !s.phone.touchReady());
  error = false;
  present();
  assert(shell::tap(s, 177, 230) && tick("OK", 24));
  assert(!tick("RING", 12023) && !s.phone.touchReady());
  assert(tick("RING", 12024) && s.phoneFeedback);
  present();
  assert(shell::tap(s, 177, 230) && tick("OK", 12025));
  assert(tick("NO CARRIER", 12026) && saves == 2 && !s.phone.missed() && !s.phone.withheld());
  assert(s.phone.request(PhoneAction::dial, s.appGeneration) && tick("", 12027));
  assert(last == PhoneAction::dial && !std::strcmp(s.phone.peer(), s.phone.draft().number));
  assert(!tick(clip, 12028) && !tick("RING", 12029));
  assert(s.phone.overlay() == PhoneOverlay::dialing && !shell::callerName(s));
  assert(tick("BUSY", 12030) && !s.phone.peer()[0]);
  assert(tick("RING", 12031) && tick("+CLCC: 1,1,0,0,0", 12032));
  assert(tick("+CLCC: 1,1,0,0,0,\"+12025550142\",145", 12033));
  assert(!std::strcmp(shell::callerName(s), "Mira Rao"));
  assert(calls.observeRestart());
  s.phone.setFailed();
  assert(!s.phone.controlsCall() && !s.phone.peer()[0]);
}

int main() {
  repeatedContacts();
  callerNumberFormats();
  callFlow();
  outcomes();
  fixture::failReads(false);
  shell::State state;
  apps::RegistrationPolicy policy;
  state.automaticTime = false;
  state.preferences.saved.cellularMessages = true;
  assert(!apps::messagesAllowed(state,false));
  assert(apps::messagesAllowed(state,true));
  state.historyResult = messages::LoadResult::error;
  assert(!apps::messagesAllowed(state,true));
  state.historyResult = messages::LoadResult::ready;
  state.preferences.saved.cellularMessages = false;
  assert(!apps::messagesAllowed(state,true));
  assert(!policy.evaluate(state,0,false,false,false,true).open);
  state.page = shell::Page::cellularSettings;
  assert(!policy.evaluate(state,0,false,false,false,true).open);
  state.page = shell::Page::cellular;
  assert(policy.evaluate(state,0,false,false,false,false).open);
  assert(!policy.evaluate(state,0,true,true,false,false).open);
  state.page = shell::Page::phone;
  assert(!policy.evaluate(state,0,false,false,false,false).open);
  assert(policy.evaluate(state,0,false,false,false,true).open);
  state.page = shell::Page::home;
  apps::observeNetworkTime(state,{2026,12,16,0,330},[] { assert(false); return 0; });
  state.automaticTime = true;
  assert(policy.evaluate(state,5,false,false,false,false).open);
  assert(policy.evaluate(state,60004,false,false,false,false).open);
  assert(state.timeWaiting);
  assert(!policy.evaluate(state,60005,false,false,false,false).open && !state.timeWaiting);
  state.automaticTime = false;
  policy.evaluate(state,60006,false,false,false,false);
  state.automaticTime = true;
  assert(policy.evaluate(state,60007,false,false,false,false).open);
  apps::observeNetworkTime(state,{2026,12,16,74459,330},[] { return 60008; });
  assert(state.clock.fromNetwork && !state.timeWaiting);
  assert(!policy.evaluate(state,60008,false,false,false,false).open);
  assert(shell::updateStatus(state,60008) && !std::strcmp(state.status.time,"02:10"));
  assert(state.status.date.day == 17 && state.status.offsetMinutes == 330);
  apps::observeNetworkTime(state,{2026,12,16,5400,-210},[] { return 61000; });
  assert(shell::updateStatus(state,61000) && !std::strcmp(state.status.time,"22:00"));
  assert(state.status.date.day == 15 && state.status.offsetMinutes == -210);
  apps::observeNetworkTime(state,{2026,2,29,12345,330},[] { return 61000; });
  assert(!shell::updateStatus(state,61000) && state.status.date.day == 15);
  auto intent = policy.evaluate(state,60009,false,true,false,false);
  assert(intent.sms && intent.open);
  state.powerAction = shell::PowerAction::sleep;
  assert(!policy.evaluate(state,60010,false,true,false,true).open);
  intent = policy.evaluate(state,60011,true,false,true,false);
  assert(intent.open && intent.sms);
  state.phone.setRing();
  intent = policy.evaluate(state,60012,true,false,false,true);
  assert(intent.open && !intent.sms);

  shell::State cellOff;
  apps::RegistrationPolicy radios;
  cellOff.preferences.saved.cellularMessages = true;
  cellOff.preferences.cellularEnabled = false;
  for (auto page : {shell::Page::home, shell::Page::phone, shell::Page::cellular}) {
    cellOff.page = page;
    assert(!apps::messagesAllowed(cellOff,true));
    const auto blocked = radios.evaluate(cellOff,60000,false,true,true,true);
    assert(!blocked.open && !blocked.sms && !cellOff.timeWaiting);
  }
  apps::observeNetworkTime(cellOff,{2026,12,24,0,330},[] { assert(false); return 0; });
  assert(!cellOff.clock.valid);
  cellOff.page = shell::Page::home;
  cellOff.preferences.cellularEnabled = true;
  assert(radios.evaluate(cellOff,100000,false,false,false,true).open);
  apps::observeNetworkTime(cellOff,{2026,12,24,0,330},[] { return 100001; });
  assert(!radios.evaluate(cellOff,100002,false,false,false,true).open);
  cellOff.preferences.cellularEnabled = false;
  assert(!radios.evaluate(cellOff,100003,false,false,false,true).open);
  assert(shell::updateStatus(cellOff,160001) && !std::strcmp(cellOff.status.time,"05:31"));
  cellOff.preferences.cellularEnabled = cellOff.retryNetworkTime = true;
  assert(radios.evaluate(cellOff,160002,false,false,false,true).open);
  apps::observeNetworkTime(cellOff,{2026,12,25,0,330},[] { return 160003; });
  assert(!cellOff.retryNetworkTime && !radios.evaluate(cellOff,160004,false,false,false,true).open);

  shell::State screen;
  cellular::CallStateService calls;
  unsigned saves = 0, changes = 0;
  bool watching = false;
  auto observe = [&](cellular::VoiceEvent event) {
    cellular::VoiceObservation observation;
    observation.event = event;
    apps::observeVoice(screen, calls, observation, nullptr, [] {},
        [&](cellular::CallState) { ++changes; },
        [&](const cellular::CallRecord& record) {
          ++saves;
          assert(record.unixStart == 0 && record.unixEnd == 0);
        }, [&](bool active) { watching = active; });
  };
  screen.shade.open = true;
  observe(cellular::VoiceEvent::ring);
  assert(!screen.shade.open);
  assert(watching && screen.phone.overlay() == cellular::PhoneOverlay::ringing);
  observe(cellular::VoiceEvent::active);
  observe(cellular::VoiceEvent::held);
  assert(watching && screen.phone.overlay() == cellular::PhoneOverlay::held);
  observe(cellular::VoiceEvent::ended);
  observe(cellular::VoiceEvent::ended);
  assert(!watching && saves == 1 && changes == 4);

  screen.voiceAvailable = true;
  std::strcpy(screen.phone.draft().number, "+12025550101");
  assert(screen.phone.request(cellular::PhoneAction::dial,screen.appGeneration));
  ++screen.appGeneration;
  offline::poll(screen,1);
  assert(!screen.voiceAvailable && screen.cellular.modem == cellular::Modem::unavailable);
  assert(!screen.phoneFeedback);
  assert(screen.phone.request(cellular::PhoneAction::dial,screen.appGeneration));
  assert(offline::poll(screen,2) && screen.phoneFeedback);
  assert(!offline::poll(screen,3));
  apps::OfflineSms disabled;
  assert(!disabled.ready() && !disabled.requestSend("+12025550101","test"));

  int order = 0;
  assert(apps::pollTelephony(screen, {false,true}, 23,
      [&](shell::State&, uint32_t t) {
        assert(++order == 1 && t == 23);
        return cellular::PhoneAction::none;
      },
      [&](apps::Registration r, uint32_t t) {
        assert(++order == 2 && !r.sms && r.open && t == 23);
        return true;
      },
      [&] { assert(++order == 3); return cellular::Snapshot{}; },
      [&](const cellular::Snapshot&, bool changed) { assert(++order == 4 && changed); }));
  assert(order == 4 && !std::strcmp(screen.phoneFeedback, "Call command failed"));
}
