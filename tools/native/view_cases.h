#pragma once
#include "shell/shell.h"
#include <cstring>

template<class Draw>
void viewCases(Draw emit) {
  shell::State state;
  messages::History history;
  state.history = &history;
  std::strcpy(history.entries[0].body, "Synthetic message");
  std::strcpy(history.entries[0].address, "+15550100001");
  history.count = 1;
  state.messageTotal = 1;
  state.sms.visible = state.sms.count = state.sms.conversations = 1;
  state.recordStore = true;
  state.sms.ids[0] = 1;
  state.historyResult = messages::LoadResult::ready;
  state.contactBook.count = 1;
  state.contactsResult = contacts::LoadResult::ready;
  std::strcpy(state.contactBook.entries[0].name, "Ada");
  std::strcpy(state.contactBook.entries[0].number, history.entries[0].address);
  state.notebook.available = true;
  state.map.connected = true;
  auto draw = [&](shell::PowerAction action) { emit(state,action); };
  for (size_t index = 0; index < shell::homeRows; ++index) {
    state.selection = index;
    state.page = shell::Page::home;
    draw(shell::PowerAction::none);
    state.page = shell::Page::app;
    draw(shell::PowerAction::none);
  }
  {
    shell::State phone;
    phone.gadget.supported = true;
    emit(phone, shell::PowerAction::none);
    shell::key(phone, 'w');
    emit(phone, shell::PowerAction::none);
  }
  for (int i = int(shell::Page::input); i <= int(shell::Page::phone); ++i) {
    state.page = static_cast<shell::Page>(i);
    draw(shell::PowerAction::none);
  }
  state.notebook.available = false;
  state.messageFeedback = "Could not delete message";
  state.phoneFeedback = "Call command failed";
  state.powerMessage = "Still busy. Try again.";
  state.contactMessage = "Save failed. Draft kept.";
  state.timeMessage = "Invalid time";
  state.compose.feedback = "Message history is full";
  state.historyResult = messages::LoadResult::error;
  state.contactsResult = contacts::LoadResult::error;
  for (size_t index = 0; index < shell::homeRows; ++index) {
    state.selection = index;
    state.page = shell::Page::app;
    draw(shell::PowerAction::none);
  }
  for (int i = int(shell::Page::input); i <= int(shell::Page::phone); ++i) {
    state.page = static_cast<shell::Page>(i);
    draw(shell::PowerAction::none);
  }
  state.selection = shell::notesApp;
  state.page = shell::Page::app;
  auto& book = state.notebook;
  book.available = true;
  book.count = 3;
  std::strcpy(book.items[0].title, "Weekend plans");
  std::strcpy(book.items[1].title, "Grocery list");
  std::strcpy(book.items[2].title, "Books to read");
  draw(shell::PowerAction::none);
  std::strcpy(book.title, book.items[0].title);
  std::strcpy(book.body, "Bring the camera and a notebook.\nMeet at the station at 8:30.\n\nPick up coffee on the way.");
  book.screen = notes::Screen::detail;
  draw(shell::PowerAction::none);
  book.screen = notes::Screen::editor;
  notes::focus(book, notes::Field::body);
  draw(shell::PowerAction::none);
  book.screen = notes::Screen::confirmDelete;
  draw(shell::PowerAction::none);
  state.page = shell::Page::phone;
  state.selection = shell::phoneApp;
  state.phone.setRing();
  draw(shell::PowerAction::none);
  state.phone.setActive();
  draw(shell::PowerAction::none);
  state.phone.setHeld();
  draw(shell::PowerAction::none);
  draw(shell::PowerAction::shutdown);

  // Review all mobile pages with the same date and time, including the
  // extremes of the status strip and a failed preferences write.
  {
    shell::State mobile;
    mobile.selection = shell::settingsApp;
    mobile.settingsSelection = 3;
    mobile.preferences.wifi = radio::State::on;
    mobile.preferences.bluetooth = radio::State::off;
    mobile.preferences.saved.wifi = mobile.preferences.saved.cellularMessages = true;
    mobile.voiceAvailable = true;
    mobile.cellular.modem = cellular::Modem::ready;
    mobile.cellular.network = cellular::Network::home;
    mobile.cellular.sim = cellular::Sim::ready;
    mobile.cellular.rssi = 22;
    mobile.battery.percent = 82;
    mobile.battery.charge = power::Charge::idle;
    mobile.battery.supply = power::Supply::battery;
    mobile.unreadCount = 1;
    clocksvc::setNetworkTime(mobile.clock, {2026,12,16}, 74459, 330, 0);
    shell::updateStatus(mobile, 0);
    auto preview = [&](shell::Page page) {
      mobile.page = page;
      emit(mobile, shell::PowerAction::none);
    };
    preview(shell::Page::home);
    preview(shell::Page::app);
    preview(shell::Page::cellularSettings);
    preview(shell::Page::dateTime);
    shell::tap(mobile, 20, shell::editTimeY);
    preview(shell::Page::timeForm);
    preview(shell::Page::diagnostics);
    preview(shell::Page::radios);
    preview(shell::Page::battery);
    preview(shell::Page::statistics);
    mobile.preferences.error = settings::Error::restore;
    mobile.settingsSelection = 5;
    mobile.status.fixture = true;
    mobile.status.battery = 100;
    mobile.status.charge = shell::ChargeState::charging;
    preview(shell::Page::app);
    mobile.status = {};
    mobile.status.timeWaiting = true;
    preview(shell::Page::dateTime);
    mobile.cellular = {};
    mobile.cellular.modem = cellular::Modem::unavailable;
    mobile.voiceAvailable = false;
    preview(shell::Page::cellularSettings);

    mobile = {};
    mobile.selection = shell::settingsApp;
    mobile.preferences.wifi = mobile.preferences.bluetooth = radio::State::on;
    mobile.cellular.modem = cellular::Modem::ready;
    mobile.cellular.network = cellular::Network::home;
    mobile.cellular.sim = cellular::Sim::ready;
    mobile.cellular.rssi = 22;
    mobile.battery.percent = 82;
    mobile.battery.supply = power::Supply::battery;
    mobile.battery.charge = power::Charge::idle;
    mobile.unreadCount = 2;
    clocksvc::setNetworkTime(mobile.clock, {2026,12,24}, 25080, 330, 0);
    shell::updateStatus(mobile, 0);
    preview(shell::Page::home);
    mobile.shade.open = true;
    preview(shell::Page::home);
    mobile.preferences.wifi = mobile.preferences.bluetooth = radio::State::off;
    mobile.preferences.cellularEnabled = false;
    mobile.cellular = {};
    mobile.shade.focus = shell::ShadeItem::cellular;
    shell::updateStatus(mobile, 0);
    preview(shell::Page::home);
    mobile.shade.open = false;
    preview(shell::Page::power);
    mobile.shade.open = true;
    mobile.shade.focus = shell::ShadeItem::power;
    mobile.cellularStopping = true;
    mobile.unreadCount = 1;
    shell::updateStatus(mobile, 0);
    preview(shell::Page::app);
    mobile = {};
    mobile.shade.open = true;
    mobile.cellular.modem = cellular::Modem::unavailable;
    mobile.shade.focus = shell::ShadeItem::close;
    shell::updateStatus(mobile, 0);
    preview(shell::Page::home);
  }

  // A complete conversation on the actual 240 x 320 canvas. Use fictional
  // numbers throughout, including the one unknown sender.
  shell::State demo;
  messages::History texts;
  demo.history = &texts;
  demo.contactsResult = contacts::LoadResult::ready;
  std::strcpy(demo.status.time, "09:42");
  demo.status.cellular = shell::LinkState::connected;
  demo.status.signal = 4;
  demo.status.battery = 82;
  demo.status.wifi = demo.status.bluetooth = shell::LinkState::off;
  demo.status.unreadMessages = true;
  const char* mira = "+12025550142";
  auto contact = [&](const char* name, const char* number) {
    auto& person = demo.contactBook.entries[demo.contactBook.count++];
    std::strcpy(person.name, name);
    std::strcpy(person.number, number);
  };
  auto add = [&](const char* peer, const char* body, unsigned minute, bool mine, bool unread) {
    auto& m = texts.entries[texts.count++];
    std::strcpy(m.address, peer);
    std::strcpy(m.body, body);
    m.direction = mine ? messages::Direction::outgoing : messages::Direction::incoming;
    m.status = mine ? messages::Status::sent : messages::Status::received;
    m.unread = unread;
    m.unixSeconds = mine ? 0 : 1767258000 + 60 * minute;
  };
  auto screen = [&]() { emit(demo, shell::PowerAction::none); };
  contact("Mira", mira);
  contact("Dev", "+12025550132");
  contact("Neha", "+12025550168");
  add(mira, "Coffee today?", 2, false, false);
  add("+12025550168", "See you tomorrow.", 5, false, false);
  add("+12025550178", "Your order is ready.", 16, false, false);
  add("+12025550132", "On my way.", 25, true, false);
  add(mira, "Meet at the usual place?", 35, true, false);
  add(mira, "Yes, by the window.", 39, false, true);
  add(mira, "Want me to order for you?", 42, false, true);
  shell::key(demo, '\n');
  screen();
  shell::key(demo, '\n');
  screen();
  texts.entries[5].unread = texts.entries[6].unread = false;
  demo.status.unreadMessages = false;
  shell::refreshLegacy(demo);
  shell::key(demo, 's');
  shell::key(demo, 'r');
  for (const char* p = "Yes, one flat white please."; *p; ++p) shell::key(demo, *p);
  screen();
  shell::key(demo, '\x1b');
  screen();
  shell::key(demo, '\n');
  demo.compose.mode = shell::ComposeMode::uncertain;
  demo.compose.feedback = "Send uncertain";
  screen();
  add(mira, demo.compose.body, 43, true, false);
  shell::sentMessage(demo);
  screen();
  shell::key(demo, '\n');
  demo.recordStore = true;
  screen();
  shell::key(demo, 'd');
  screen();
  demo.contactsResult = contacts::LoadResult::error;
  screen();

  // Both product menus, the first deliberate roll, and every pip layout.
  shell::State extras;
  extras.status = demo.status;
  auto preview = [&] { emit(extras, shell::PowerAction::none); };
  shell::key(extras, 'w');
  shell::key(extras, '\n');
  preview();
  extras.gadget.supported = true;
  extras.touchAvailable = extras.keyboardAvailable = true;
  extras.gadget.connected = true;
  preview();
  shell::key(extras, 's');
  preview();
  shell::key(extras, '\n');
  preview();
  shell::key(extras, '\b');
  shell::key(extras, 'w');
  shell::key(extras, '\n');
  preview();
  for (uint32_t i = 0; i < 6; ++i) {
    extras.dice.roll([i] { return i; });
    preview();
  }
}
