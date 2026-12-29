#include "../src/shell/shell.h"
#include "../src/apps/entry.h"
#include "../src/shell/render_queue.h"

#include <cassert>
#include <cstring>
#include <initializer_list>

namespace {
bool probeFailure() {
  return false;
}

bool probeReady() {
  return true;
}

void testHomeScroll() {
  using namespace shell;
  State s;
  assert(!touchEvent(s, 20, 300, true));
  assert(touchEvent(s, 0, 0, false) && s.selection == mapsApp);
  assert(key(s, '\b') && s.page == Page::home);
  s.gadget.supported = true;
  assert(appCount == homeRows + 1 && !tap(s, homeUpX, homeArrowY));
  assert(!tap(s, homeDownX - 1, homeArrowY) && !tap(s, homeDownX, homeArrowY + homeArrowSize));
  assert(key(s, 's') && s.selection == extrasApp && s.homeFirst == 1);
  assert(key(s, 's') && s.selection == messagesApp && s.homeFirst == 0);
  assert(key(s, 'w') && s.selection == extrasApp && s.homeFirst == 1);
  assert(key(s, 'w') && s.selection == mapsApp && s.homeFirst == 1);
  assert(key(s, '\n') && s.map.action == maps::Action::load);
  assert(key(s, '\b') && s.homeFirst == 1 && s.page == Page::home);
  assert(!tap(s, 60, firstRowY + homeRowBody));
  assert(tap(s, 60, firstRowY) && s.selection == contactsApp);
  assert(key(s, '\b') && s.homeFirst == 1);
  assert(tap(s, homeUpX, homeArrowY) && !s.homeFirst && s.selection == messagesApp);
  assert(tap(s, homeDownX + homeArrowSize - 1, homeArrowY + homeArrowSize - 1));
  assert(!tap(s, homeDownX, homeArrowY) && s.homeFirst == 1);
  auto swipe = [&](int from, int to, bool moved) {
    assert(!touchEvent(s, 100, from, true));
    assert(touchEvent(s, 103, to, true) == moved);
    assert(!touchEvent(s, 100, from, true)); // reversal cannot scroll again
    assert(!touchEvent(s, 0, 0, false));
    assert(s.page == Page::home && !s.shade.open);
  };
  swipe(240, 20, false);
  swipe(100, 220, true);
  swipe(100, 220, false);
  swipe(260, 100, true);
  assert(s.homeFirst == 1 && s.selection == extrasApp);
  assert(!touchEvent(s, 100, 300, true));
  assert(!touchEvent(s, 180, 260, true)); // horizontal drag
  assert(!touchEvent(s, 0, 0, false));
  assert(!touchEvent(s, 100, 300, true));
  assert(!touchEvent(s, 100, 288, true)); // neither tap nor swipe
  assert(!touchEvent(s, 0, 0, false));
  assert(!touchEvent(s, 100, 300, true));
  assert(!touchEvent(s, 103, 302, true));
  assert(touchEvent(s, 0, 0, false) && !std::strcmp(pageName(s), "Extras") && !gadgetOpen(s));
  const auto generation = s.appGeneration;
  assert(extraCount(s) == 2 && key(s, 'w') && s.extraSelection == 1);
  assert(key(s, '\n') && gadgetOpen(s) && !s.gadget.active);
  assert(key(s, '\b') && !gadgetOpen(s) && s.extraSelection == 1 && s.appGeneration == generation);
  assert(key(s, 's') && s.extraSelection == 0);
  assert(!tap(s, 20, firstRowY + extraBody));
  assert(tap(s, 20, firstRowY + extraPitch) && gadgetOpen(s));
  assert(tap(s, 20, backTop) && !std::strcmp(pageName(s), "Extras"));
  assert(key(s, '\b') && s.homeFirst == 1 && s.page == Page::home);
  assert(!touchEvent(s, 100, 300, true));
  assert(key(s, 'q') && s.shade.open);
  assert(!touchEvent(s, 0, 0, false) && s.shade.open && s.page == Page::home);
}

void testDice() {
  using namespace shell;
  State s;
  assert(key(s, 'w') && key(s, '\n') && s.selection == extrasApp);
  assert(extraCount(s) == 1 && !key(s, 's') && !key(s, 'w'));
  assert(!tap(s, rowInset, firstRowY + extraPitch));
  assert(tap(s, rowInset, firstRowY) && s.page == Page::dice);
  assert(!s.dice.face && !s.dice.pending && !s.dice.rolls);
  assert(!tap(s, dice::left - 1, 120) && !tap(s, dice::left + dice::side, 120));
  assert(!tap(s, 120, dice::top + dice::side) && !tap(s, 120, dice::buttonY - 1));
  assert(!tap(s, 120, dice::buttonY + dice::buttonHeight) && !tap(s, 228, dice::buttonY));
  assert(!key(s, 's') && !s.dice.pending);
  assert(touchEvent(s, 120, 150, true) && s.dice.pending);
  uint32_t word = UINT32_MAX - 3;
  s.dice.roll([&] { return word++; });  // Reject all four surplus words, then accept zero.
  assert(word == 1 && s.dice.face == 1 && s.dice.rolls == 1 && !s.dice.pending);
  assert(!touchEvent(s, 120, 152, true) && !touchEvent(s, 0, 0, false) && !s.dice.pending);
  for (uint32_t i = 0; i < 6; ++i) {
    assert(key(s, i % 2 ? ' ' : '\n') && s.dice.pending);
    s.dice.roll([&] { return 6 + i; });
    assert(s.dice.face == i + 1 && s.dice.rolls == i + 2);
  }
  assert(tap(s, 227, dice::buttonY) && s.dice.pending);
  s.dice.roll([] { return UINT32_MAX - 4; });
  assert(s.dice.face == 6 && s.dice.rolls == 8);
  assert(tap(s, 40, 10) && s.shade.open && key(s, '\b') && s.dice.rolls == 8);
  assert(tap(s, 20, backTop) && s.page == Page::app && s.extraSelection == 0);
  assert(key(s, '\n') && s.page == Page::dice && !s.dice.face && !s.dice.rolls);
  assert(key(s, '\b') && key(s, '\b') && s.page == Page::home && s.homeFirst == 1);
}

void testShade() {
  using namespace shell;
  State s;
  assert(!tap(s, 12, 32) && !tap(s, 240, 0));
  assert(touchEvent(s, 239, 31, true) && s.shade.open);
  assert(!touchEvent(s, 200, 55, true) && !touchEvent(s, 200, 120, true));
  assert(!touchEvent(s, 200, 120, false) && s.settingsAction == settings::Item::none);
  assert(!tap(s, 40, 145) && !tap(s, 228, 128) && !tap(s, 25, 266));
  assert(tap(s, 227, 141) && s.settingsAction == settings::Item::wifi);
  assert(tap(s, 12, 148) && s.settingsAction == settings::Item::bluetooth);
  assert(tap(s, 12, 233) && s.settingsAction == settings::Item::cellular);
  s.settingsAction = settings::Item::none;
  assert(tap(s, 227, 315) && !s.shade.open);
  assert(key(s, 'q') && s.shade.open && s.shade.focus == ShadeItem::wifi);
  assert(key(s, 'w') && key(s, '\n') && s.page == Page::power && !s.shade.open);
  assert(key(s, '\b') && s.shade.open && s.shade.focus == ShadeItem::power);
  assert(key(s, 'w') && key(s, '\n') && !s.shade.open);
  assert(tap(s, 45, 166) && tap(s, 45, 190) && tap(s, 20, editTimeY));
  const auto generation = s.appGeneration;
  assert(key(s, '\n') && key(s, '2'));
  assert(tap(s, 0, 0) && !tap(s, 20, backTop) && s.shade.open);
  assert(tap(s, 166, 39) && s.page == Page::power);
  assert(tap(s, 50, powerFirstY) && s.powerAction == PowerAction::none && s.powerMessage);
  assert(tap(s, 50, powerSecondY) && s.page == Page::power);
  assert(key(s, '\b') && s.shade.open && s.page == Page::timeForm);
  assert(key(s, '\b') && s.timeFocused && key(s, '4'));
  assert(!std::strcmp(s.dateText, "24") && generation == s.appGeneration);
  assert(!std::strcmp(clocksvc::weekday({2026,12,24}), "Thursday"));
  assert(!std::strcmp(clocksvc::weekday({2028,2,29}), "Tuesday"));
  assert(!*clocksvc::weekday({2027,2,29}));
  for (auto page : {Page::sleeping, Page::keyboardTest, Page::touchTest, Page::cellular,
                    Page::input, Page::power, Page::shutdownConfirm, Page::messageDelete}) {
    s.page = page;
    assert(!tap(s, 24, 20) && !s.shade.open);
  }
}

void testSettingsControls() {
  using namespace shell;
  State s;
  assert(tap(s, 20, 165) && s.selection == settingsApp);
  const auto generation = s.appGeneration;
  const Page pages[] = {Page::cellularSettings, Page::radios, Page::battery,
                        Page::dateTime, Page::statistics, Page::diagnostics};
  for (size_t i = 0; i < settingsCount; ++i) {
    const int top = firstRowY + i * settingsPitch;
    assert(!tap(s, rowInset - 1, top));
    assert(!tap(s, rowInset, top + settingsBody));
    assert(tap(s, rowInset + rowWidth - 1, top + settingsBody - 1));
    assert(s.page == pages[i] && s.settingsAction == settings::Item::none);
    assert(key(s, '\b') && s.page == Page::app && s.settingsSelection == i);
  }
  assert(tap(s, 20, 80) && s.page == Page::cellularSettings);
  assert(!tap(s, 20, smsToggleY - 1));
  assert(key(s, '\n') && s.settingsAction == settings::Item::cellular);
  s.settingsAction = settings::Item::none;
  assert(key(s, 's') && key(s, '\n') && s.settingsAction == settings::Item::cellularMessages);
  s.settingsAction = settings::Item::none;
  assert(key(s, '\b') && key(s, 's') && key(s, '\n'));
  assert(s.page == Page::radios && !tap(s, 20, wifiToggleY + settingsBody));
  assert(tap(s, 20, wifiToggleY) && s.settingsAction == settings::Item::wifi);
  s.settingsAction = settings::Item::none;
  assert(key(s, 'w') && key(s, '\n') && s.settingsAction == settings::Item::bluetooth);
  s.settingsAction = settings::Item::none;
  assert(tap(s, 20, backTop) && tap(s, 20, 155));
  assert(tap(s, 20, saverToggleY) && s.settingsAction == settings::Item::batterySaver);
  s.settingsAction = settings::Item::none;
  assert(key(s, '\b') && tap(s, 20, 190) && tap(s, 20, editTimeY));
  assert(key(s, '\n') && key(s, '1'));
  s.phone.setRing();
  assert(!key(s, '7') && !std::strcmp(s.dateText, "1"));
  s.phone.setEnded(false);
  assert(s.timeFocused && key(s, '7') && !std::strcmp(s.dateText, "17"));
  assert(key(s, '\x1b') && s.page == Page::dateTime && s.automaticTime);
  assert(key(s, '\b') && s.appGeneration == generation);
  assert(key(s, '\b') && s.page == Page::home && s.selection == settingsApp);
}

void testStatistics() {
  shell::State state;
  assert(shell::tap(state, 20, 170));
  const auto generation = state.appGeneration;
  unsigned samples = 0;
  auto enter = [&](shell::Page before) {
    apps::onEntry(state, before, false, [] { assert(false); }, [] { assert(false); },
                  [&] { ++samples; });
  };
  assert(shell::tap(state, 20, 230));
  enter(shell::Page::app);
  enter(shell::Page::statistics);
  assert(samples == 1 && state.appGeneration == generation);
  assert(std::strcmp(shell::pageName(state), "System Statistics") == 0);
  state.statistics.heapFreeBytes = 204800;
  state.statistics.heapTotalBytes = 262144;
  state.statistics.nvs.totalEntries = 630;
  const auto available = shell::formatStatistics(state.statistics);
  assert(std::strcmp(available.heap, "204800 / 262144 bytes free") == 0);
  assert(std::strcmp(available.nvs, "0 / 630 entries free") == 0);
  assert(std::strcmp(available.psram, "Unavailable") == 0);
  state.statistics.psramFreeBytes = 8385887;
  state.statistics.psramTotalBytes = 8388607;
  const auto psram = shell::formatStatistics(state.statistics);
  assert(std::strcmp(psram.psram, "8385887 / 8388607 B free") == 0);

  state.statistics.nvs = {};
  const auto missingStorage = shell::formatStatistics(state.statistics);
  assert(std::strcmp(missingStorage.heap, available.heap) == 0);
  assert(std::strcmp(missingStorage.nvs, "Unavailable") == 0);
  assert(shell::key(state, '\b') && state.page == shell::Page::app);
  assert(shell::key(state, '\n') && state.page == shell::Page::statistics);
  enter(shell::Page::app);
  assert(samples == 2);
  state.statistics.heapFreeBytes = 0;
  state.statistics.heapTotalBytes = 0;
  state.statistics.nvs.freeEntries = 606;
  state.statistics.nvs.totalEntries = 630;
  const auto missingHeap = shell::formatStatistics(state.statistics);
  assert(std::strcmp(missingHeap.heap, "Unavailable") == 0);
  assert(std::strcmp(missingHeap.nvs, "606 / 630 entries free") == 0);
  assert(shell::tap(state, 12, shell::backTop) && state.page == shell::Page::app);
  assert(state.settingsSelection == 4 && state.appGeneration == generation);
  assert(shell::tap(state, 12, shell::backTop) && state.page == shell::Page::home);
}

void testMessageAddressLabel() {
  shell::State state;
  auto& contact = state.contactBook.entries[0];
  state.contactBook.count = 1;
  state.contactsResult = contacts::LoadResult::ready;
  std::strcpy(contact.name, "Ada Example");
  std::strcpy(contact.number, "+12025550101");

  messages::Message message;
  std::strcpy(message.address, contact.number);
  assert(std::strcmp(shell::messageAddressLabel(state, message), "Ada Example") == 0);
  assert(std::strcmp(message.address, contact.number) == 0);

  std::strcpy(message.address, "+12025550102");
  assert(std::strcmp(shell::messageAddressLabel(state, message), message.address) == 0);
  std::strcpy(message.address, "EXAMPLE");
  assert(std::strcmp(shell::messageAddressLabel(state, message), message.address) == 0);

  std::strcpy(message.address, contact.number);
  state.contactsResult = contacts::LoadResult::error;
  assert(std::strcmp(shell::messageAddressLabel(state, message), "Private number") == 0);

  message.direction = messages::Direction::outgoing;
  assert(std::strcmp(shell::messageAddressLabel(state, message), "Private number") == 0);
  state.contactsResult = contacts::LoadResult::ready;
  assert(std::strcmp(shell::messageAddressLabel(state, message), "Ada Example") == 0);
  std::strcpy(message.address, "+12025550102");
  assert(std::strcmp(shell::messageAddressLabel(state, message), message.address) == 0);
}

void testCompose() {
  shell::State state;
  assert(shell::key(state, '\n') && shell::key(state, 'n'));
  assert(state.page == shell::Page::composeMessage);
  assert(state.compose.focused && shell::key(state, '+') && shell::key(state, '1'));
  assert(std::strcmp(shell::addressLabel(state, state.compose.recipient), "+1") == 0);
  assert(shell::key(state, '\n') && state.compose.feedback);
  assert(shell::key(state, '2') && shell::key(state, '3') && shell::key(state, '\n'));
  assert(shell::key(state, 'a') && shell::key(state, 'b') && shell::key(state, '\b'));
  assert(std::strcmp(state.compose.body, "a") == 0 && !state.compose.sendRequested);
  assert(shell::key(state, '\n') && !state.compose.sendRequested);
  assert(shell::key(state, '\n') && state.compose.sendRequested);
  state.compose.sendRequested = false;
  assert(shell::key(state, '\b') && state.compose.mode == shell::ComposeMode::discard);
  assert(shell::key(state, '\n') && state.compose.body[0]);
  assert(shell::key(state, '\b') && shell::key(state, 's'));
  assert(shell::key(state, '\n') && state.page == shell::Page::app);
  assert(shell::tap(state, 110, shell::contactsNavTop + 4));
  assert(state.page == shell::Page::composeMessage && state.compose.body[0] == '\0');
}

void testContactCompose() {
  shell::State state;
  assert(shell::tap(state, 20, shell::firstRowY + shell::contactsApp * shell::homeRowHeight));
  state.contactsResult = contacts::LoadResult::ready;
  state.contactBook.count = 1;
  auto& contact = state.contactBook.entries[0];
  contact.id = 1;
  std::strcpy(contact.name, "Ada Example");
  std::strcpy(contact.number, "+12025550101");
  assert(shell::key(state, '\n') && state.page == shell::Page::contactDetail);
  assert(shell::tap(state, 20, shell::contactMessageY + 3));
  assert(state.page == shell::Page::composeMessage && state.compose.focused);
  assert(std::strcmp(shell::addressLabel(state, state.compose.recipient), contact.name) == 0);
  assert(std::strcmp(state.compose.recipient, contact.number) == 0);
  assert(!shell::tap(state, 20, 99));
  assert(shell::key(state, 'x') && std::strcmp(state.compose.body, "x") == 0);
  assert(shell::key(state, '\n') && state.compose.field == shell::ComposeField::send);
  assert(shell::key(state, 's') && state.compose.field == shell::ComposeField::body);
  assert(shell::key(state, 'w') && state.compose.field == shell::ComposeField::send);
  assert(shell::key(state, '\n') && state.compose.sendRequested);
  assert(std::strcmp(state.compose.recipient, contact.number) == 0);
  state.compose.sendRequested = false;
  assert(shell::key(state, '\b') && state.compose.mode == shell::ComposeMode::discard);
  assert(shell::key(state, '\n') && state.compose.body[0]);
  assert(shell::key(state, '\b') && shell::key(state, 's'));
  assert(shell::key(state, '\n') && state.page == shell::Page::contactDetail);
  assert(shell::key(state, 'm') && state.page == shell::Page::composeMessage);
  assert(state.compose.body[0] == '\0');
  assert(shell::tap(state, 12, shell::backTop) && state.page == shell::Page::contactDetail);
  assert(shell::key(state, 'e') && state.page == shell::Page::contactForm);
  assert(std::strcmp(state.contactForm.number, contact.number) == 0);
}
}

int main() {
  testHomeScroll();
  testDice();
  testShade();
  testSettingsControls();
  testStatistics();
  testCompose();
  testMessageAddressLabel();
  testContactCompose();
  shell::State state;
  assert(state.page == shell::Page::home);
  assert(shell::key(state, 'w') && state.selection == shell::extrasApp);
  assert(shell::key(state, 's') && state.selection == 0);
  assert(!shell::tap(state, 20, shell::firstRowY + shell::homeRowBody));

  assert(!shell::tap(state, 197, 285));
  assert(!shell::tap(state, 197, 277));
  assert(!shell::tap(state, 192, 54) && state.page == shell::Page::home);
  assert(shell::key(state, 'p') && state.page == shell::Page::power);
  assert(shell::key(state, '\b') && state.page == shell::Page::home);

  for (size_t i = 0; i < shell::appCount; ++i) {
    if (i == shell::homeRows) assert(shell::tap(state, shell::homeDownX, shell::homeArrowY));
    assert(shell::tap(state, 20, shell::firstRowY + (i - state.homeFirst) * shell::homeRowHeight));
    const auto expectedPage = i == shell::phoneApp ? shell::Page::phone : shell::Page::app;
    assert(state.page == expectedPage && state.selection == i);
    if (i == shell::phoneApp) {
      assert(shell::key(state, '1'));
      assert(shell::key(state, '\n'));
    } else {
      assert(!shell::key(state, 'a') && state.length == 0);
    }
    assert(shell::key(state, '\b') && state.page == shell::Page::home);
  }

  assert(shell::key(state, 's') && state.selection == 0);
  for (size_t i = 0; i < shell::appCount; ++i) {
    const auto expectedPage = i == shell::phoneApp ? shell::Page::phone : shell::Page::app;
    assert(shell::key(state, '\n') && state.page == expectedPage);
    assert(state.selection == i);
    assert(shell::key(state, '\b') && state.page == shell::Page::home);
    if (i + 1 < shell::appCount) {
      assert(shell::key(state, 's'));
    }
  }

  assert(shell::key(state, 's') && !state.homeFirst);
  assert(shell::tap(state, 20, 170));
  assert(shell::key(state, 'w') && shell::key(state, '\n'));
  assert(state.page == shell::Page::diagnostics);
  assert(shell::key(state, '\n') && state.page == shell::Page::input);
  assert(!shell::key(state, 'x') && state.length == 0);
  assert(shell::tap(state, 32, shell::inputTop + 4) && state.focused);
  assert(shell::key(state, 'a'));
  assert(shell::key(state, '1'));
  assert(shell::key(state, '\b') && std::strcmp(state.text, "a") == 0);
  assert(shell::key(state, '\n') && !state.focused);
  assert(!shell::key(state, 'x') && std::strcmp(state.text, "a") == 0);
  assert(shell::tap(state, 12, shell::backTop + 3) && state.page == shell::Page::diagnostics);
  assert(shell::key(state, '\b') && state.page == shell::Page::app);
  assert(shell::key(state, '\b') && state.page == shell::Page::home);

  shell::start(state, probeFailure);
  assert(state.page == shell::Page::home && state.modem == shell::StartupOutcome::failed);
  // Exercise the longest independent fields, including a stale low flag.
  shell::StatusSnapshot longest;
  longest.wifi = longest.bluetooth = shell::LinkState::disconnected;
  longest.charge = shell::ChargeState::full;
  longest.battery = 100;
  longest.lowBattery = true;
  assert(std::strcmp(shell::formatStatus(longest).second,
                     "WiFi down  BT down  Bat 100% full LOW") == 0);
  longest.battery = 15;
  assert(std::strcmp(shell::formatStatus(longest).second,
                     "WiFi down  BT down  Bat 15% full LOW") == 0);

  const auto unknown = shell::formatStatus(state.status);
  assert(std::strcmp(unknown.first, "--:--  Cell --") == 0);
  assert(std::strcmp(unknown.second, "WiFi --  BT --  Bat -- --") == 0);
  assert(shell::key(state, 's') && shell::key(state, '\n'));
  assert(std::strcmp(shell::pageName(state), "Contacts") == 0);
  assert(state.modem == shell::StartupOutcome::failed);
  assert(std::strcmp(shell::formatStatus(state.status).first, unknown.first) == 0);
  assert(shell::key(state, '\b') && state.page == shell::Page::home);

  shell::start(state, probeReady);
  assert(state.page == shell::Page::home && state.modem == shell::StartupOutcome::ready);
  std::memcpy(state.status.time, "12:34", sizeof(state.status.time));
  state.status.cellular = shell::LinkState::connected;
  state.status.signal = 3;
  state.status.wifi = shell::LinkState::disconnected;
  state.status.bluetooth = shell::LinkState::off;
  state.status.battery = 72;
  state.status.charge = shell::ChargeState::charging;
  state.status.fixture = true;
  const auto fixture = shell::formatStatus(state.status);
  assert(std::strcmp(fixture.first, "12:34  Cell 3/5  DEMO") == 0);
  assert(std::strcmp(fixture.second, "WiFi down  BT off  Bat 72% chg") == 0);

  assert(!shell::updateStatus(state, 0));

  assert(shell::tap(state, 20, 170) && shell::tap(state, 20, 270));
  assert(std::strcmp(shell::formatStatus(state.status).second, fixture.second) == 0);
  assert(shell::tap(state, 30, shell::firstRowY + 3) && state.page == shell::Page::touchTest);
  assert(shell::touchEvent(state, 110, 125, true) && state.touchSeen && state.touchDown);
  assert(state.touchX == 110 && state.touchY == 125);
  assert(!shell::touchEvent(state, 110, 125, true));
  assert(shell::touchEvent(state, 0, 0, false) && !state.touchDown);
  assert(state.touchX == 110 && state.touchY == 125);
  assert(shell::key(state, '\b') && state.page == shell::Page::diagnostics);
  assert(shell::tap(state, 30, shell::firstRowY + shell::settingsPitch + 3));
  assert(state.page == shell::Page::keyboardTest);
  assert(shell::keyboardEvent(state, 20, 'a', true) && state.keyDown);
  assert(shell::keyboardEvent(state, 20, 'a', false) && !state.keyDown);
  assert(shell::keyboardEvent(state, 21, '\n', true) && state.keyValue == '\n');
  assert(shell::keyboardEvent(state, 11, '\b', true) && state.page == shell::Page::diagnostics);
  assert(shell::key(state, '\b') && state.page == shell::Page::app);
  assert(shell::key(state, '\b') && state.page == shell::Page::home);

  shell::start(state, nullptr);
  assert(shell::updateStatus(state, 0));
  assert(std::strcmp(shell::formatStatus(state.status).first, "--:--  Cell off") == 0);
  assert(!shell::updateStatus(state, 1000));
  state.unreadCount = 1;
  assert(shell::updateStatus(state, 1000) && state.status.unreadMessages);
  state.unreadCount = 0;
  assert(shell::updateStatus(state, 1000) && !state.status.unreadMessages);

  // Reach manual time with no known date, then correct an invalid time.
  assert(shell::tap(state, 20, 170));
  assert(shell::key(state, 'w') && state.settingsSelection == 5);
  assert(shell::key(state, 'w') && state.settingsSelection == 4);
  assert(shell::key(state, 'w') && state.settingsSelection == 3);
  assert(shell::key(state, '\n') && state.page == shell::Page::dateTime);
  assert(shell::key(state, 's') && shell::key(state, '\n'));
  assert(std::strcmp(shell::pageName(state), "Edit date & time") == 0);
  assert(shell::key(state, 'w') && state.timeField == shell::TimeField::apply);
  assert(shell::key(state, 'w') && state.timeField == shell::TimeField::entry);
  assert(shell::key(state, '\n') && state.timeFocused);
  assert(shell::key(state, '9') && shell::key(state, '9'));
  assert(shell::key(state, '\n') && !state.timeFocused);
  assert(shell::key(state, '\n') && state.timeApply);
  shell::applyTime(state, 1000);
  assert(state.timeMessage != nullptr && state.page == shell::Page::timeForm);
  assert(!state.clock.valid && !shell::updateStatus(state, 1000));

  // Touch can focus the field and apply the corrected keyboard entry.
  assert(shell::tap(state, 20, shell::timeEntryY) && state.timeFocused);
  assert(shell::key(state, '\b') && shell::key(state, '\b'));
  for (const char digit : "2359") {
    if (digit != '\0') assert(shell::key(state, digit));
  }
  assert(shell::tap(state, 20, shell::timeApplyY) && state.timeApply);
  shell::applyTime(state, 2000);
  assert(state.page == shell::Page::dateTime && state.clock.valid);
  assert(shell::updateStatus(state, 2000) && std::strcmp(state.status.time, "23:59") == 0);
  assert(!shell::updateStatus(state, 61999));
  assert(shell::updateStatus(state, 62000) && std::strcmp(state.status.time, "00:00") == 0);
  assert(shell::updateStatus(state, 122000) && std::strcmp(state.status.time, "00:01") == 0);
  assert(!clocksvc::setTime(state.clock, "24:00", 122000));
  assert(!clocksvc::setTime(state.clock, "00:60", 122000));
  assert(!clocksvc::setTime(state.clock, " 1:23", 122000));
  assert(!shell::updateStatus(state, 122000));

  assert(shell::tap(state, 20, shell::editTimeY));
  assert(shell::key(state, '\b') && state.page == shell::Page::dateTime);
  assert(!shell::updateStatus(state, 122000));
  assert(shell::key(state, '\b') && state.page == shell::Page::app);
  assert(shell::key(state, '\b') && state.page == shell::Page::home);

  // Service readings drive the same status snapshot on Home and in apps.
  state.preferences.wifi = radio::State::on;
  state.preferences.bluetooth = radio::State::off;
  state.battery.percent = 15;
  state.battery.charge = power::Charge::charging;
  state.cellular.modem = cellular::Modem::ready;
  state.cellular.sim = cellular::Sim::ready;
  state.cellular.network = cellular::Network::roaming;
  state.cellular.rssi = 22;
  assert(shell::updateStatus(state, 122000));
  const auto live = shell::formatStatus(state.status);
  assert(std::strcmp(live.first, "00:01  Cell 4/5") == 0);
  assert(std::strcmp(live.second, "WiFi on  BT off  Bat 15% chg LOW") == 0);

  assert(shell::tap(state, 20, shell::firstRowY) && state.page == shell::Page::app);
  state.cellular.rssi = 23;
  assert(!shell::updateStatus(state, 122000));  // Same signal bars.
  assert(std::strcmp(shell::formatStatus(state.status).second, live.second) == 0);
  state.cellular.rssi = -1;
  assert(shell::updateStatus(state, 122000));
  assert(std::strcmp(shell::formatStatus(state.status).first, "00:01  Cell on --") == 0);

  state.cellular.network = cellular::Network::searching;
  state.battery.percent = 100;
  state.battery.charge = power::Charge::full;
  state.preferences.wifi = radio::State::unavailable;
  state.preferences.bluetooth = radio::State::on;
  assert(shell::updateStatus(state, 122000));
  const auto changed = shell::formatStatus(state.status);
  assert(std::strcmp(changed.first, "00:01  Cell down") == 0);
  assert(std::strcmp(changed.second, "WiFi --  BT on  Bat 100% full") == 0);

  state.cellular.network = cellular::Network::unknown;
  state.battery = {};
  assert(shell::updateStatus(state, 122000));
  const auto unavailable = shell::formatStatus(state.status);
  assert(std::strcmp(unavailable.first, "00:01  Cell --") == 0);
  assert(std::strcmp(unavailable.second, "WiFi --  BT on  Bat -- --") == 0);
  shell::start(state, nullptr);
  assert(shell::updateStatus(state, 0) && std::strcmp(state.status.time, "--:--") == 0);

  shell::start(state, nullptr);
  state.selection = shell::appCount;
  assert(!shell::key(state, '\n') && state.page == shell::Page::home);
  for (size_t app = 0; app < shell::appCount; ++app) {
    state.selection = app;
    assert(shell::key(state, '\n'));
    const auto expectedPage = app == shell::phoneApp ? shell::Page::phone : shell::Page::app;
    assert(state.selection == app && state.page == expectedPage && !state.focused);
    assert(shell::key(state, '\b') && state.page == shell::Page::home);
  }
  assert(shell::key(state, 's') && !state.homeFirst);
  assert(!shell::touchEvent(state, 20, shell::firstRowY, true));
  assert(shell::touchEvent(state, 0, 0, false));
  assert(state.selection == shell::messagesApp);
  const auto firstGeneration = state.appGeneration;
  state.page = shell::Page::composeMessage;
  state.compose.sending = true;
  state.compose.sendGeneration = firstGeneration;
  assert(shell::acceptsComposeCompletion(state));
  assert(!shell::key(state, '\b') && state.appGeneration == firstGeneration);
  state.compose.sending = false;
  assert(shell::key(state, '\b') && shell::key(state, '\b'));
  assert(!shell::touchEvent(state, 20, shell::firstRowY, true));
  assert(!shell::touchEvent(state, 20, shell::firstRowY, true));
  assert(shell::touchEvent(state, 0, 0, false));
  state.page = shell::Page::composeMessage;
  state.compose.sending = true;
  state.compose.sendGeneration = firstGeneration;
  assert(!shell::acceptsComposeCompletion(state));

  // The legacy profile also groups replies and wraps across inbox pages.
  shell::State paged;
  messages::History history;
  paged.history = &history;
  history.count = 11;
  for (size_t i = 0; i < history.count; ++i) {
    std::strcpy(history.entries[i].address, "1230");
    history.entries[i].address[3] = '0' + i % 10;
  }
  history.entries[10].direction = messages::Direction::outgoing;
  assert(shell::key(paged, '\n') && paged.sms.conversations == 10);
  assert(shell::key(paged, 'w') && paged.sms.listIndex == 9 && paged.sms.first == 8);
  assert(!shell::tap(paged, 185, 291));
  assert(shell::key(paged, 's') && paged.sms.listIndex == 0);
  assert(shell::tap(paged, 50, 78) && paged.page == shell::Page::conversation);
  assert(paged.sms.count == 2 && paged.sms.position == 1);
  assert(shell::tap(paged, 120, 140) && paged.page == shell::Page::messageDetail);
  assert(!shell::key(paged, 'd'));  // no record deletion on legacy NVS
  assert(shell::key(paged, '\b') && paged.page == shell::Page::conversation);
  assert(shell::key(paged, '\b') && paged.page == shell::Page::app);

  shell::State contactCall;
  contactCall.page = shell::Page::contactDetail;
  contactCall.selection = shell::contactsApp;
  contactCall.contactBook.count = 1;
  contactCall.voiceAvailable = true;
  contactCall.status.cellular = shell::LinkState::connected;
  std::strcpy(contactCall.contactBook.entries[0].name, "Ada Example");
  std::strcpy(contactCall.contactBook.entries[0].number, "+12025550101");
  assert(shell::tap(contactCall, 20, shell::contactCallY + 3));
  assert(contactCall.page == shell::Page::phone);
  assert(std::strcmp(contactCall.phoneContactName, "Ada Example") == 0);
  assert(std::strcmp(contactCall.phone.draft().number, "+12025550101") == 0);
  assert(contactCall.phone.take(contactCall.appGeneration) == cellular::PhoneAction::dial);
  contactCall.page = shell::Page::contactDetail;
  contactCall.status.cellular = shell::LinkState::off;
  assert(shell::key(contactCall, 'c') && contactCall.page == shell::Page::phone);
  assert(contactCall.phoneFeedback != nullptr);
  assert(contactCall.phone.take(contactCall.appGeneration) == cellular::PhoneAction::none);
  assert(shell::key(contactCall, '5'));
  assert(contactCall.phoneContactName[0] == '\0');
  assert(std::strcmp(contactCall.phone.draft().number, "5") == 0);

  shell::State interrupted;
  interrupted.page = shell::Page::composeMessage;
  interrupted.compose.focused = true;
  interrupted.phone.setRing();
  assert(!shell::key(interrupted, 'x'));
  assert(shell::key(interrupted, '\n'));
  assert(interrupted.phone.take(interrupted.appGeneration) == cellular::PhoneAction::answer);
  interrupted.phone.setActive();
  assert(shell::key(interrupted, '\b'));
  assert(interrupted.phone.take(interrupted.appGeneration) == cellular::PhoneAction::hangup);
  assert(interrupted.page == shell::Page::composeMessage && interrupted.compose.focused);
  interrupted.phone.setEnded(false);
  assert(shell::key(interrupted, 'x'));

  // A held finger cannot answer when the e-paper finally finishes. Only a
  // successful body for this ring enables the two visible rectangles.
  shell::State ringing;
  ringing.phone.setRing();
  assert(!shell::touchEvent(ringing, 63, 235, true));
  shell::FrameSnapshot frame;
  frame.capture(ringing, {});
  auto present = [&] {
    shell::acknowledgeCallControls(ringing, frame.request, shell::FrameResult::complete);
  };
  frame.request.statusOnly = true;
  present();
  assert(!ringing.phone.touchReady());
  frame.request.statusOnly = false;
  shell::acknowledgeCallControls(ringing, frame.request, shell::FrameResult::busyTimeout);
  assert(!ringing.phone.touchReady());
  ringing.phone.setEnded(false);
  ringing.phone.setRing();
  present();
  assert(!ringing.phone.touchReady());
  frame.capture(ringing, {});
  present();
  assert(ringing.phone.touchReady() && !shell::touchEvent(ringing, 63, 235, true));
  assert(!shell::touchEvent(ringing, 63, 235, false));
  assert(!shell::touchEvent(ringing, 114, 230, true));
  assert(!shell::touchEvent(ringing, 126, 230, true));
  assert(!shell::touchEvent(ringing, 126, 230, false));
  for (int y = 0; y < 320; ++y) {
    for (int x = 0; x < 240; ++x) {
      const bool hit = y >= 216 && y < 284;
      const bool accept = hit && x >= 12 && x < 114;
      const bool decline = hit && x >= 126 && x < 228;
      assert(shell::touchEvent(ringing, x, y, true) == (accept || decline));
      assert(!shell::touchEvent(ringing, x, y, true));
      assert(!shell::touchEvent(ringing, x, y, false));
      using cellular::PhoneAction;
      assert(ringing.phone.take(0) == (accept ? PhoneAction::answer :
                                      decline ? PhoneAction::reject : PhoneAction::none));
    }
  }
  assert(shell::key(ringing, '\b'));
  assert(ringing.phone.take(0) == cellular::PhoneAction::reject);
  auto locked = [&] {
    frame.capture(ringing, {});
    present();
    for (int y = 0; y < 320; ++y) {
      for (int x = 0; x < 240; ++x) {
        assert(!shell::touchEvent(ringing, x, y, true));
        assert(!shell::touchEvent(ringing, x, y, false));
      }
    }
    assert(!shell::tap(ringing, 63, 235) && !shell::tap(ringing, 177, 235));
    assert(ringing.phone.take(0) == cellular::PhoneAction::none);
    assert(ringing.page == shell::Page::home);
  };
  ringing.phone.submitted(cellular::PhoneAction::answer, 1);
  locked();
  ringing.phone.setActive();
  locked();
  ringing.phone.setHeld();
  locked();
  ringing.phone.setEnded(false);
  ringing.phone.setDialing();
  locked();
  assert(shell::key(ringing, '\b'));
  assert(ringing.phone.take(0) == cellular::PhoneAction::hangup);
  ringing.phone.submitted(cellular::PhoneAction::hangup, 2);
  locked();
  assert(!shell::touchEvent(ringing, 20, shell::firstRowY, true));
  ringing.phone.setEnded(false);
  assert(!shell::tap(ringing, 20, shell::firstRowY));
  frame.capture(ringing, {});
  present();
  assert(!shell::touchEvent(ringing, 20, shell::firstRowY, true));
  assert(!shell::touchEvent(ringing, 20, shell::firstRowY, false));
  assert(!shell::touchEvent(ringing, 20, shell::firstRowY, true));
  assert(shell::touchEvent(ringing, 0, 0, false));

  shell::State timeState{};
  assert(timeState.automaticTime);
  const clocksvc::Date last{2026,12,31};
  assert(clocksvc::setNetworkTime(timeState.clock, last, 86399, 0, 1000));
  assert(shell::updateStatus(timeState, 1000) && std::strcmp(timeState.status.time, "23:59") == 0);
  assert(shell::updateStatus(timeState, 2000) && std::strcmp(timeState.status.time, "00:00") == 0);
  assert(timeState.status.date.year == 2027 && timeState.status.date.month == 1);
  assert(shell::tap(timeState, 20, 170) && shell::tap(timeState, 20, 190));
  assert(shell::tap(timeState, 20, shell::editTimeY));
  assert(!std::strcmp(timeState.dateText, "01/01/2027"));
  assert(shell::tap(timeState, 20, shell::dateEntryY));
  for (const char* p = "29022027"; *p; ++p) assert(shell::key(timeState, *p));
  assert(shell::tap(timeState, 20, shell::timeApplyY));
  shell::applyTime(timeState, 2000);
  assert(timeState.timeMessage && timeState.automaticTime && timeState.clock.fromNetwork);
  assert(!std::strcmp(timeState.dateText, "29/02/2027"));
  assert(shell::key(timeState, '\n') && shell::key(timeState, '\b') && shell::key(timeState, '8'));
  // A notice while editing must leave the draft alone.
  assert(clocksvc::setNetworkTime(timeState.clock, last, 45000, 330, 2000));
  assert(shell::updateStatus(timeState, 2000) && !std::strcmp(timeState.dateText,"29/02/2028"));
  assert(shell::tap(timeState, 20, shell::timeEntryY));
  for (const char* p = "0830"; *p; ++p) assert(shell::key(timeState, *p));
  shell::applyTime(timeState, 2000);
  assert(!timeState.automaticTime);
  assert(shell::updateStatus(timeState, 2000) && std::strcmp(timeState.status.time, "08:30") == 0);
  assert(timeState.status.date.day == 29 && timeState.status.date.year == 2028);
  assert(shell::tap(timeState, 20, shell::automaticToggleY));
  assert(timeState.automaticTime && !timeState.clock.fromNetwork);
  assert(!shell::updateStatus(timeState, 2000));
  assert(clocksvc::setNetworkTime(timeState.clock, last, 30600, 0, 2000));
  assert(shell::updateStatus(timeState, 2000));
  assert(clocksvc::setNetworkTime(timeState.clock, {2026,12,30}, 30600, 0, 2000));
  assert(shell::updateStatus(timeState, 2000) && timeState.status.date.day == 30);
  assert(shell::tap(timeState, 20, shell::automaticToggleY));
  assert(!timeState.automaticTime && !timeState.clock.fromNetwork);
  assert(shell::updateStatus(timeState, 2000 + 86400000ULL * 62));
  assert(timeState.status.date.month == 3 && timeState.status.date.day == 2);
  clocksvc::Date date{};
  assert(!clocksvc::parseDate("29/02/2100", date) && !clocksvc::parseDate("31/04/2026", date));
  assert(clocksvc::parseDate("29/02/2000", date));
  assert(clocksvc::setNetworkTime(timeState.clock, {2028,3,1}, 60, -60, 1));
  assert(timeState.clock.date.month == 2 && timeState.clock.date.day == 29);
  assert(clocksvc::setNetworkTime(timeState.clock, last, 86000, 330, 1));
  assert(timeState.clock.date.year == 2027 && timeState.clock.date.day == 1);
  assert(!clocksvc::setNetworkTime(timeState.clock, last, 86400, 0, 1));
  assert(!clocksvc::setNetworkTime(timeState.clock, last, 0, 1441, 1));
}
