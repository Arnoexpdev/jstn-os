#include "apps/compose.h"
#include "apps/conversation_view.h"
#include "apps/history.h"
#include <cassert>
#include <string>
#include <vector>

namespace {
using namespace shell;
constexpr char saved[] = "+12025550142";
constexpr char other[] = "+12025550168";

struct Canvas {
  std::string printed;
  int scale = 1, x = 0, y = 0;
  void setTextColor(uint16_t) {}
  void setTextSize(int value) { scale = value; }
  void setCursor(int left, int top) { x = left; y = top; }
  void drawRect(int left, int top, int width, int height, uint16_t) {
    assert(left >= 0 && top > 31 && left + width <= 240 && top + height <= 320);
  }
  void fillRect(int l, int t, int w, int h, uint16_t c) { drawRect(l, t, w, h, c); }
  void drawFastHLine(int l, int t, int w, uint16_t c) { drawRect(l, t, w, 1, c); }
  void write(uint8_t ch) {
    assert(x >= 0 && y > 31 && x + 6 * scale <= 240 && y + 8 * scale <= 320);
    printed += char(ch);
    x += 6 * scale;
  }
  void print(const char* str) { while (*str) write(*str++); }
  void print(char ch) { write(ch); }
};

struct Store {
  static constexpr uint32_t limit = 256;
  std::vector<records::Entry<messages::Message>> rows;
  size_t visits = 0;
  bool fail = false;
  template<class Visitor>
  records::Status visit(Visitor emit, uint32_t* count = nullptr) {
    ++visits;
    if (count) *count = rows.size();
    for (const auto& e : rows) emit(e);
    return fail ? records::Status::corrupt : records::Status::ok;
  }
  void add(const char* number, const char* body, bool unread = false, bool mine = false) {
    rows.emplace_back();
    auto& record = rows.back();
    record.id = rows.size() * 2;
    auto& m = record.value;
    std::strcpy(m.address, number);
    std::strcpy(m.body, body);
    m.unread = unread;
    if (mine) {
      m.direction = messages::Direction::outgoing;
      m.status = messages::Status::sent;
    }
  }
};

struct Fixture {
  State s;
  messages::History window;
  Store store;
  uint32_t count = 0;
  Fixture() {
    s.contactsResult = contacts::LoadResult::ready;
    for (const auto* number : {saved, other}) {
      auto& c = s.contactBook.entries[s.contactBook.count++];
      std::strcpy(c.number, number);
      std::strcpy(c.name, "Mira");
    }
  }
  void refresh(bool rebuild = true) {
    assert(apps::refreshHistory(s, store, window, count, rebuild) == records::Status::ok);
    assert(window.count <= messagesPerPage);
  }
  void input(const char* text) {
    while (*text) {
      assert(shell::key(s, *text++));
      if (s.sms.request != SmsRequest::none) refresh(false);
    }
  }
  void tap(int x, int y) {
    assert(shell::tap(s, x, y));
    if (s.sms.request != SmsRequest::none) refresh(false);
  }
  std::string screen(const char* expect = "Mira") {
    Canvas canvas;
    conversations::draw(canvas, s);
    assert(canvas.printed.find(expect) != std::string::npos);
    assert(canvas.printed.find("5550142") == std::string::npos);
    assert(canvas.printed.find("5550168") == std::string::npos);
    return canvas.printed;
  }
};

void privacyAndRouting() {
  Fixture a;
  auto& s = a.s;
  a.store.add(saved, "Call on +1 (202) 555-0142", true);
  a.store.add(other, "Same name, separate thread");
  a.store.add("ALERT", "This is read only.");
  a.store.add("+12025550178", "Unknown number");
  a.store.add(saved, "Please call me later at +12025550142", true);
  a.refresh();
  a.input("\n");
  assert(a.screen().find("*2") != std::string::npos && s.sms.conversations == 4);
  a.screen("+12025550178");
  assert(!displayedMessages(s).ids[0]);
  a.tap(32, 92);
  assert(s.sms.count == 2 && s.sms.position == 0 && s.sms.dividerCount == 2);
  auto text = a.screen();
  assert(text.find("555-0142") == std::string::npos);
  assert(displayedMessages(s).ids[0] == 2 && displayedMessages(s).ids[1] == 10);
  assert(shell::tap(s, 18, 12) && s.shade.open);
  assert(!displayedMessages(s).ids[0] && !displayedMessages(s).ids[1]);
  assert(shell::tap(s, 18, 12) && !s.shade.open && displayedMessages(s).ids[0] == 2);
  s.phone.setRing();
  assert(!displayedMessages(s).ids[0] && !displayedMessages(s).ids[1]);
  s.phone.setEnded(false);
  assert(!shell::tap(s, 40, 295));
  std::strcpy(s.contactBook.entries[0].name, "Mira +12025550142");
  a.screen();
  s.phone.presented(s.phone.controlsEpoch());
  std::strcpy(s.contactBook.entries[0].name, "Mira");
  a.input("\n");
  a.screen();
  a.input("d");
  a.screen("Cancel");
  a.input("\n");
  assert(!s.deleteId && s.page == Page::messageDetail);
  a.input("\b");
  a.input("sr");
  assert(a.screen().find("1202555") == std::string::npos);
  a.input(saved);
  a.screen();
  assert(!std::strcmp(s.compose.body, saved));
  a.tap(40, 295);
  a.screen("Discard this draft?");
  a.input("\b");
  assert(s.compose.focused);
  a.input("\x1bs\n\b");
  assert(conversations::inbox(s));
  a.input("n");
  for (const char* digit = saved; *digit; ++digit) {
    assert(shell::key(s, *digit));
    assert(a.screen("Next").find("1202") == std::string::npos);
  }
  a.screen();
  a.input("\n");
  assert(s.page == Page::conversation && s.sms.count == 2);
  a.input("\bs");
  const auto visits = a.store.visits;
  a.input("s\n");
  assert(a.store.visits == visits + 1);
  a.screen("Read only");
  assert(!shell::key(s, 'r'));
  a.input("\b");
  s.contactsResult = contacts::LoadResult::error;
  assert(a.screen("Private number").find("5550178") == std::string::npos);
  assert(!shell::key(s, 'n'));
  a.tap(44, 80);
  a.screen("Private number");
  assert(!shell::key(s, 'r'));
  a.store.fail = true;
  assert(apps::refreshHistory(s, a.store, a.window, a.count) == records::Status::corrupt);
  assert(!s.sms.visible && conversations::inbox(s) && !shell::key(s, '\n'));
  a.screen("Cannot read messages");
}

void pagingAndArrivals() {
  Fixture a;
  auto& s = a.s;
  a.store.add(saved, "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight\nnine\nten\n11\n12\n13", true);
  for (int i = 0; i < 240; ++i) {
    auto peer = std::to_string(400000 + i);
    a.store.add(peer.c_str(), "other");
  }
  for (int i = 0; i < 13; ++i) a.store.add(saved, "older", false, true);
  a.refresh();
  a.input("\n");
  a.tap(190, 292);
  assert(s.sms.first == 4 && s.sms.listIndex == 4);
  a.tap(30, 292);
  a.input("w");
  assert(s.sms.listIndex == 240);
  a.input("s\n");
  assert(s.sms.count == 14 && s.sms.ids[0] == 2 && s.sms.position == 0);
  a.screen("* Open to read");
  assert(!displayedMessages(s).ids[0]);
  a.input("\n");
  assert(!displayedMessages(s).ids[0]);
  a.input("s");
  assert(displayedMessages(s).ids[0] == 2);
  a.store.rows[0].value.unread = false;
  a.refresh();
  a.input("\b");
  a.store.add(saved, "Just arrived", true);
  a.refresh();
  assert(s.sms.position == 0 && s.sms.unread == 1);
  a.screen("1 new J");
  a.tap(190, 290);
  assert(s.sms.position == 14 && conversations::current(s).unread);
  a.input("rDraft");
  a.store.add(saved, "Another text", true);
  a.refresh();
  assert(s.compose.newArrival && !std::strcmp(s.compose.body, "Draft") && a.count == 256);
  a.screen("Draft kept");
  a.input("\x1bs\n");
  assert(s.page == Page::conversation && s.sms.count == 16);
  a.input("\b");
  assert(s.sms.badges[0] == 2 && s.sms.conversations == 241);
}

struct Service {
  unsigned requests = 0;
  messages::SendResult result = messages::SendResult::pending;
  bool ready() const { return true; }
  messages::SendResult sendResult() const { return result; }
  bool requestSend(const char* address, const char* body) {
    assert(!std::strcmp(address, saved) && !std::strcmp(body, "Test []"));
    ++requests;
    return true;
  }
};

void arrivalsAndLimits() {
  Fixture a;
  auto& s = a.s;
  a.store.add(saved, "Old");
  a.store.add(other, "Selected");
  a.refresh();
  a.input("\n");
  a.store.add(saved, "Latest", true);
  a.refresh();
  assert(s.sms.listIndex == 1 && !std::strcmp(s.sms.peer, other));
  assert(!std::strcmp(messageAt(s, 0).address, saved) && s.sms.badges[0] == 1);
  a.input("\n");
  a.store.add(other, "Follow me", true);
  a.refresh();
  assert(s.sms.position == 1 && s.sms.divider == 1);
  assert(displayedMessages(s).ids[1] == 8);
  a.input("\n");
  a.store.add(other, "Keep details still", true);
  a.refresh();
  assert(!std::strcmp(conversations::current(s).body, "Follow me"));
  a.input("\br");
  const auto visits = a.store.visits;
  for (int i = 0; i < 80; ++i) a.input("[");
  a.input("x");
  a.screen("160/160");
  assert(std::strlen(s.compose.body) == 80 && a.store.visits == visits);
  a.input("\n\n");
  Service service;
  assert(apps::updateCompose(s, service, [] { return true; }, [] { return true; }));
  a.screen("Message history is full");
  assert(!service.requests && std::strlen(s.compose.body) == 80);
  a.input("\n");
  assert(apps::updateCompose(s, service, [] { return false; }, [] { return false; }));
  a.screen("Settings > Cellular > SMS");
  assert(!service.requests);
}

void separateSpellings() {
  Fixture a;
  a.store.add(saved, "First");
  a.store.add("2025550142", "Second");
  a.store.add("12025550142", "Third");
  a.refresh();
  a.input("\n");
  a.screen("Private number");
  assert(a.s.sms.conversations == 3);
  a.input("\nr");
  assert(!std::strcmp(a.s.compose.recipient, "12025550142"));
  a.screen("Private number");
}

void sendAndRetry() {
  Fixture a;
  auto& s = a.s;
  Service service;
  auto update = [&]() {
    return apps::updateCompose(s, service, [] { return true; }, [] { return false; });
  };
  a.refresh();
  a.input("s\n\nm");
  a.screen();
  a.input("Test []\n");
  a.screen("9/160");
  assert(!update() && !service.requests);
  a.input("\n");
  assert(update() && service.requests == 1 && !shell::key(s, '\b'));
  assert(!update());
  service.result = messages::SendResult::uncertain;
  assert(update());
  a.screen("Send uncertain");
  a.input("\n\n");
  assert(s.compose.mode == ComposeMode::resend && !update() && service.requests == 1);
  a.screen("Send again");
  a.input("s\n");
  assert(update() && service.requests == 2);
  service.result = messages::SendResult::failed;
  assert(update());
  a.screen("Send failed");
  a.tap(178, 295);
  assert(update() && service.requests == 3);
  service.result = messages::SendResult::sent;
  a.store.add(saved, "Test []", false, true);
  assert(update());
  a.refresh();
  assert(s.page == Page::conversation && !s.compose.body[0]);
  a.screen("Sent");
  a.input("\bm");
  assert(s.page == Page::conversation && s.sms.count == 1);
}
}

int main() {
  privacyAndRouting();
  pagingAndArrivals();
  arrivalsAndLimits();
  separateSpellings();
  sendAndRetry();
}
