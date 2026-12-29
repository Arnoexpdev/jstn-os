#include "../src/contacts/contacts.h"
#include "../src/os/hal/blob_store.h"
#include "../src/messages/history.h"
#include "../src/power/battery.h"
#include "../src/settings/settings.h"
#include "../src/shell/shell.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {
std::map<std::string, std::vector<uint8_t>> records;
bool failReads = false;
bool failWrites = false;
unsigned writes = 0;
bool failWifi = false;
radio::State wifi = radio::State::off;
radio::State bluetooth = radio::State::off;

radio::State observeWifi() {
  return wifi;
}

radio::State observeBluetooth() {
  return bluetooth;
}

radio::ToggleResult setWifi(bool enabled) {
  if (failWifi) {
    return {false, wifi};
  }
  wifi = enabled ? radio::State::on : radio::State::off;
  return {true, wifi};
}

radio::ToggleResult setBluetooth(bool enabled) {
  bluetooth = enabled ? radio::State::on : radio::State::off;
  return {true, bluetooth};
}

const settings::Radio wifiControl{setWifi, observeWifi};
const settings::Radio bluetoothControl{setBluetooth, observeBluetooth};

void testPreferences() {
  settings::State state;
  settings::start(state, wifiControl, bluetoothControl);
  assert(state.error == settings::Error::none);
  assert(!state.saved.wifi && !state.saved.bluetooth && !state.saved.batterySaver);
  assert(!state.saved.cellularMessages);
  assert(state.wifi == radio::State::off && state.bluetooth == radio::State::off);

  failWifi = true;
  settings::toggle(state, settings::Item::wifi, wifiControl, bluetoothControl);
  assert(state.error == settings::Error::radio && state.wifi == radio::State::off);
  assert(!state.saved.wifi && records.empty());
  failWifi = false;

  failWrites = true;
  settings::toggle(state, settings::Item::wifi, wifiControl, bluetoothControl);
  assert(state.error == settings::Error::save && !state.saved.wifi && wifi == radio::State::off);
  settings::toggle(state, settings::Item::batterySaver, wifiControl, bluetoothControl);
  assert(!state.saved.batterySaver && state.error == settings::Error::save);
  settings::toggle(state, settings::Item::cellularMessages, wifiControl, bluetoothControl);
  assert(!state.saved.cellularMessages && state.error == settings::Error::save);
  failWrites = false;

  settings::toggle(state, settings::Item::wifi, wifiControl, bluetoothControl);
  settings::toggle(state, settings::Item::bluetooth, wifiControl, bluetoothControl);
  settings::toggle(state, settings::Item::batterySaver, wifiControl, bluetoothControl);
  settings::toggle(state, settings::Item::cellularMessages, wifiControl, bluetoothControl);
  assert(state.error == settings::Error::none && state.saved.batterySaver);
  assert(state.wifi == radio::State::on && state.bluetooth == radio::State::on);
  assert(power::batteryPollInterval(state.saved.batterySaver) == 10000);

  wifi = radio::State::off;
  bluetooth = radio::State::off;
  settings::State rebooted;
  settings::start(rebooted, wifiControl, bluetoothControl);
  assert(rebooted.error == settings::Error::none);
  assert(rebooted.wifi == radio::State::on && rebooted.bluetooth == radio::State::on);
  assert(rebooted.saved.batterySaver);
  assert(rebooted.saved.cellularMessages && rebooted.cellularEnabled);
  const auto legacy = records.at("preferences");
  settings::toggle(rebooted, settings::Item::cellular, wifiControl, bluetoothControl);
  assert(!rebooted.cellularEnabled && rebooted.saved.cellularMessages);
  settings::start(rebooted, wifiControl, bluetoothControl);
  assert(!rebooted.cellularEnabled && rebooted.saved.wifi && rebooted.saved.bluetooth);
  failWrites = true;
  settings::toggle(rebooted, settings::Item::cellular, wifiControl, bluetoothControl);
  assert(!rebooted.cellularEnabled && rebooted.error == settings::Error::save);
  failWrites = false;
  settings::toggle(rebooted, settings::Item::cellular, wifiControl, bluetoothControl);
  assert(rebooted.cellularEnabled && records.at("preferences") == legacy);
  records["cell_power"] = {2};
  settings::start(rebooted, wifiControl, bluetoothControl);
  assert(!rebooted.cellularEnabled && rebooted.error == settings::Error::read);
  records.erase("cell_power");
  settings::toggle(rebooted, settings::Item::batterySaver, wifiControl, bluetoothControl);
  assert(power::batteryPollInterval(rebooted.saved.batterySaver) == 2500);

  records["preferences"] = {9, 7};
  settings::start(rebooted, wifiControl, bluetoothControl);
  assert(rebooted.error == settings::Error::read && !rebooted.saved.batterySaver);
  assert(rebooted.wifi == radio::State::off && rebooted.bluetooth == radio::State::off);
  assert(records["preferences"][0] == 9);

  failReads = true;
  settings::start(state, wifiControl, bluetoothControl);
  assert(state.error == settings::Error::read && state.wifi == radio::State::off);
  failReads = false;
}

void testContacts() {
  contacts::Book book;
  assert(contacts::load(book) == contacts::LoadResult::empty);
  assert(contacts::insert(book, "   ", "123") == contacts::ChangeResult::invalid);
  assert(contacts::insert(book, "Name", "12") == contacts::ChangeResult::invalid);
  assert(contacts::insert(book, "Name", "+1234567890123456") == contacts::ChangeResult::invalid);
  assert(contacts::insert(book, "Name", "12+34") == contacts::ChangeResult::invalid);
  assert(contacts::insert(book, "123456789012345678901234567890123", "123")
         == contacts::ChangeResult::invalid);
  assert(contacts::insert(book, "Ada Example", "+12025550101") == contacts::ChangeResult::saved);
  const uint32_t id = book.entries[0].id;

  contacts::Book loaded;
  assert(contacts::load(loaded) == contacts::LoadResult::ready);
  assert(std::strcmp(contacts::find(loaded, id)->number, "+12025550101") == 0);
  assert(contacts::update(loaded, id, "Ada Updated", "123") == contacts::ChangeResult::saved);
  failWrites = true;
  assert(contacts::update(loaded, id, "Rejected", "456") == contacts::ChangeResult::writeFailed);
  assert(contacts::remove(loaded, id) == contacts::ChangeResult::writeFailed);
  assert(std::strcmp(contacts::find(loaded, id)->name, "Ada Updated") == 0);
  assert(contacts::load(book) == contacts::LoadResult::ready);
  assert(std::strcmp(contacts::find(book, id)->name, "Ada Updated") == 0);
  failWrites = false;

  assert(contacts::remove(book, id) == contacts::ChangeResult::saved);
  assert(contacts::load(loaded) == contacts::LoadResult::empty && loaded.count == 0);
  assert(contacts::remove(loaded, id) == contacts::ChangeResult::missing);

  for (size_t i = 0; i < contacts::maxEntries; ++i) {
    char number[contacts::numberCapacity];
    std::snprintf(number, sizeof(number), "+1234567890123%02u", static_cast<unsigned>(i));
    assert(contacts::insert(loaded, "12345678901234567890123456789012", number)
           == contacts::ChangeResult::saved);
  }
  assert(contacts::insert(loaded, "Full", "123") == contacts::ChangeResult::full);
  assert(contacts::load(book) == contacts::LoadResult::ready);
  assert(book.count == contacts::maxEntries && book.entries[0].id > id);

  shell::State state;
  assert(shell::key(state, 's') && shell::key(state, '\n'));
  state.contactsResult = contacts::load(state.contactBook);
  assert(shell::tap(state, 170, shell::contactsNavTop + 9));
  assert(state.contactSelection == shell::contactsPerPage);
  assert(shell::key(state, '\n') && state.page == shell::Page::contactDetail);
  assert(shell::key(state, '\b') && state.page == shell::Page::app);
  assert(shell::tap(state, 24, shell::firstRowY + 3) && state.page == shell::Page::contactDetail);
  assert(shell::tap(state, 20, shell::backTop + 3) && state.page == shell::Page::app);

  failReads = true;
  state.contactsResult = contacts::load(state.contactBook);
  assert(state.contactsResult == contacts::LoadResult::error);
  assert(!shell::key(state, '\n') && !shell::tap(state, 24, shell::firstRowY + 3));
  failReads = false;
  records[contacts::storageKey][0] = 9;
  assert(contacts::load(book) == contacts::LoadResult::error);
  records.erase(contacts::storageKey);
  state.contactsResult = contacts::load(state.contactBook);
  assert(state.contactsResult == contacts::LoadResult::empty && !shell::key(state, '\n'));
}
void enter(shell::State& state, const char* text) {
  for (; *text; ++text) {
    assert(shell::key(state, *text));
  }
}

void testDuplicateNumbers() {
  using contacts::ChangeResult;
  constexpr char key[] = "dupe_test";
  const char* formats[] = {"9876500123", "+919876500123", "919876500123",
                           "00919876500123", "09876500123"};
  for (const char* original : formats) {
    contacts::Book book;
    assert(contacts::insert(book, "Mira", original, key) == ChangeResult::saved);
    assert(contacts::insert(book, "Mira", "9876500124", key) == ChangeResult::saved);
    const auto bytes = records.at(key);
    const auto before = writes;
    for (const char* alias : formats) {
      assert(contacts::insert(book, "Different", alias, key) == ChangeResult::duplicate);
      assert(contacts::update(book, 2, "Rejected", alias, key) == ChangeResult::duplicate);
    }
    assert(writes == before && records.at(key) == bytes);
    assert(book.count == 2 && book.nextId == 3);
    assert(!std::strcmp(book.entries[1].number, "9876500124"));
    assert(!std::strcmp(book.entries[1].name, "Mira"));
    assert(contacts::update(book, 1, "Mira Rao", "+919876500123", key) == ChangeResult::saved);
    assert(contacts::insert(book, "Other", "+449876500123", key) == ChangeResult::saved);
    assert(contacts::insert(book, "Other", "449876500123", key) == ChangeResult::duplicate);
    assert(contacts::remove(book, 1, key) == ChangeResult::saved);
    assert(contacts::insert(book, "New", original, key) == ChangeResult::saved);
  }

  constexpr char formKey[] = "dupe_form";
  shell::State s;
  assert(contacts::insert(s.contactBook, "Mira", "9876500123", formKey) == ChangeResult::saved);
  assert(shell::key(s, 's') && shell::key(s, '\n'));
  s.contactsResult = contacts::load(s.contactBook, formKey);
  assert(shell::tap(s, 100, shell::contactsNavTop));
  assert(shell::tap(s, 20, shell::contactNameY));
  enter(s, "Second");
  assert(shell::tap(s, 20, shell::contactNumberY));
  enter(s, "+919876500123");
  assert(shell::tap(s, 20, shell::contactSaveY));
  assert(shell::applyContactAction(s, formKey) == ChangeResult::duplicate);
  assert(s.page == shell::Page::contactForm && s.contactBook.count == 1);
  assert(s.contactMessage && !std::strcmp(s.contactMessage, "Number already saved"));
  assert(!std::strcmp(s.contactForm.name, "Second") && !std::strcmp(s.contactForm.number, "+919876500123"));
  enter(s, "\b4\n\n");
  assert(!s.contactMessage && shell::applyContactAction(s, formKey) == ChangeResult::saved);
  assert(shell::key(s, 'e') && shell::tap(s, 20, shell::contactNumberY));
  enter(s, "\b3\n\n");
  assert(shell::applyContactAction(s, formKey) == ChangeResult::duplicate);
  assert(s.page == shell::Page::contactForm && s.contactForm.id == 2);
  contacts::Book reopened;
  assert(contacts::load(reopened, formKey) == contacts::LoadResult::ready && reopened.count == 2);
  assert(!std::strcmp(reopened.entries[1].number, "+919876500124"));
}

void testContactActions() {
  using contacts::ChangeResult;
  using shell::Page;
  constexpr char key[] = "contact_actions";
  shell::State state;
  assert(shell::tap(state, 20, shell::firstRowY + shell::homeRowHeight));
  state.contactsResult = contacts::load(state.contactBook, key);
  assert(shell::tap(state, 100, shell::contactsNavTop));
  assert(shell::tap(state, 20, shell::contactNameY));
  enter(state, "atlas");
  assert(shell::tap(state, 20, shell::contactNumberY));
  enter(state, "12");
  assert(shell::tap(state, 20, shell::contactSaveY));
  assert(shell::applyContactAction(state, key) == ChangeResult::invalid);
  assert(state.page == Page::contactForm && state.contactMessage != nullptr);
  assert(std::strcmp(state.contactForm.name, "atlas") == 0);
  assert(std::strcmp(state.contactForm.number, "12") == 0 && state.contactBook.count == 0);
  enter(state, "3");
  assert(shell::tap(state, 20, shell::contactSaveY));
  assert(shell::applyContactAction(state, key) == ChangeResult::saved);
  assert(state.page == Page::contactDetail);
  const uint32_t created = state.contactBook.entries[state.contactSelection].id;

  assert(shell::key(state, 'e') && shell::key(state, '\n'));
  enter(state, " test");
  assert(shell::key(state, '\n') && shell::key(state, '\n'));
  assert(shell::key(state, '\b') && shell::key(state, '4'));
  assert(shell::key(state, '\n') && shell::key(state, '\n'));
  failWrites = true;
  assert(shell::applyContactAction(state, key) == ChangeResult::writeFailed);
  assert(state.page == Page::contactForm && state.contactMessage != nullptr);
  assert(std::strcmp(state.contactForm.name, "atlas test") == 0);
  assert(std::strcmp(state.contactForm.number, "124") == 0);
  contacts::Book reopened;
  assert(contacts::load(reopened, key) == contacts::LoadResult::ready);
  assert(std::strcmp(contacts::find(reopened, created)->name, "atlas") == 0);
  assert(std::strcmp(contacts::find(reopened, created)->number, "123") == 0);
  failWrites = false;
  assert(shell::key(state, '\n'));
  assert(shell::applyContactAction(state, key) == ChangeResult::saved);
  assert(contacts::load(reopened, key) == contacts::LoadResult::ready);
  assert(std::strcmp(contacts::find(reopened, created)->name, "atlas test") == 0);
  assert(std::strcmp(contacts::find(reopened, created)->number, "124") == 0);

  assert(contacts::insert(state.contactBook, "Keep", "456", key) == ChangeResult::saved);
  const uint32_t keep = state.contactBook.entries[1].id;
  assert(shell::tap(state, 20, shell::powerSecondY) && state.page == Page::contactDelete);
  assert(shell::tap(state, 20, shell::powerSecondY) && state.page == Page::contactDetail);
  assert(state.contactAction == shell::ContactAction::none && state.contactBook.count == 2);
  assert(shell::key(state, 'd') && shell::key(state, '\n'));
  failWrites = true;
  assert(shell::applyContactAction(state, key) == ChangeResult::writeFailed);
  assert(state.page == Page::contactDelete && state.contactMessage != nullptr);
  assert(contacts::find(state.contactBook, created) != nullptr);
  assert(contacts::load(reopened, key) == contacts::LoadResult::ready && reopened.count == 2);
  failWrites = false;
  assert(shell::tap(state, 20, shell::powerFirstY));
  assert(shell::applyContactAction(state, key) == ChangeResult::saved);
  assert(state.page == Page::app && state.contactBook.count == 1);
  assert(contacts::load(reopened, key) == contacts::LoadResult::ready && reopened.count == 1);
  assert(contacts::find(reopened, created) == nullptr && contacts::find(reopened, keep) != nullptr);
}

void testSmsHistory() {
  using namespace messages;
  History history;
  assert(load(history) == LoadResult::empty);
  Message incoming;
  std::strcpy(incoming.address, "EXAMPLE");
  std::strcpy(incoming.body, "First \xE2\x9C\x93");
  assert(append(history, incoming) == ChangeResult::saved);
  Message outgoing;
  outgoing.direction = Direction::outgoing;
  outgoing.status = Status::queued;
  outgoing.unixSeconds = 1797256800;
  std::strcpy(outgoing.address, "+12025550101");
  std::memset(outgoing.body, 'x', bodyCapacity - 5);
  std::strcpy(outgoing.body + bodyCapacity - 5, "\xF0\x9F\x93\x9E");
  assert(append(history, outgoing) == ChangeResult::saved);
  assert(setOutgoingStatus(history, 0, Status::sent) == ChangeResult::invalid);
  assert(setOutgoingStatus(history, 1, Status::uncertain) == ChangeResult::saved);
  assert(setOutgoingStatus(history, 2, Status::sent) == ChangeResult::missing);

  failWrites = true;
  assert(append(history, incoming) == ChangeResult::writeFailed && history.count == 2);
  assert(setOutgoingStatus(history, 1, Status::failed) == ChangeResult::writeFailed);
  assert(history.entries[1].status == Status::uncertain);
  History reopened;
  assert(load(reopened) == LoadResult::ready && reopened.count == 2);
  assert(reopened.entries[0].direction == Direction::incoming);
  assert(reopened.entries[0].status == Status::received && reopened.entries[0].unixSeconds == 0);
  assert(std::strcmp(reopened.entries[0].address, incoming.address) == 0);
  assert(std::strcmp(reopened.entries[0].body, incoming.body) == 0);
  assert(reopened.entries[1].direction == Direction::outgoing);
  assert(reopened.entries[1].status == Status::uncertain);
  assert(reopened.entries[1].unixSeconds == outgoing.unixSeconds);
  assert(std::strcmp(reopened.entries[1].address, outgoing.address) == 0);
  assert(std::strcmp(reopened.entries[1].body, outgoing.body) == 0);
  failWrites = false;

  failReads = true;
  assert(load(reopened) == LoadResult::error && reopened.count == 2);
  failReads = false;
  std::strcpy(incoming.body, "\xED\xA0\x80");  // UTF-8 encoding of a surrogate.
  assert(append(history, incoming) == ChangeResult::invalid);
  std::memset(incoming.body, 'x', sizeof(incoming.body));
  assert(append(history, incoming) == ChangeResult::invalid);
  for (size_t i = history.count; i < maxEntries; ++i) {
    assert(append(history, outgoing) == ChangeResult::saved);
  }
  assert(append(history, outgoing) == ChangeResult::full);
  assert(load(reopened) == LoadResult::ready && reopened.count == maxEntries);
  records[storageKey].pop_back();
  assert(load(reopened) == LoadResult::error && reopened.count == maxEntries);
}

}

storage::ReadResult storage::read(const char* key, void* data, size_t& size) {
  if (failReads) {
    return ReadResult::error;
  }
  const auto it = records.find(key);
  if (it == records.end()) {
    return ReadResult::missing;
  }
  if (it->second.size() > size) {
    return ReadResult::error;
  }
  size = it->second.size();
  std::memcpy(data, it->second.data(), size);
  return ReadResult::ok;
}

bool storage::write(const char* key, const void* data, size_t size) {
  ++writes;
  if (failWrites) {
    return false;
  }
  const auto* bytes = static_cast<const uint8_t*>(data);
  records[key] = std::vector<uint8_t>(bytes, bytes + size);
  return true;
}

int main() {
  testPreferences();
  testContacts();
  testContactActions();
  testDuplicateNumbers();
  testSmsHistory();
}
