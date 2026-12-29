#include "shell.h"
#include "../contacts/number_match.h"
#include "../apps/diagnostics_menu.h"
#include "../apps/conversations.h"
#include "../apps/conversation_index.h"
#include "../apps/notes_view.h"

#include <cstring>

namespace {
constexpr const char* kApps[] = {
    "Messages", "Contacts", "Settings", "Phone", "Notes", "Maps", "Extras", "Chat"};
static_assert(sizeof(kApps) / sizeof(*kApps) == shell::appCount + 1, "Home labels");

struct Destination {
  shell::Page page;
  const char* name;
};
constexpr Destination kExtras[] = {{shell::Page::dice, "Dice"}, {shell::Page::gadget, "Gadget"}};
static_assert(sizeof(kExtras) / sizeof(*kExtras) == shell::gadgetExtra + 1, "Extras labels");
constexpr Destination kSettings[shell::settingsCount] = {
    {shell::Page::cellularSettings, "Cellular"}, {shell::Page::radios, "Wi-Fi & Bluetooth"},
    {shell::Page::battery, "Battery"}, {shell::Page::dateTime, "Date & Time"},
    {shell::Page::statistics, "System Statistics"}, {shell::Page::diagnostics, "Hardware Diagnostics"}};

// Keep the selected app visible without changing the window on Back.
void revealSelection(shell::State& state) {
  const auto row = homeItem(state, state.selection);
  if (row < state.homeFirst) state.homeFirst = row;
  if (row >= state.homeFirst + shell::homeRows)
    state.homeFirst = row + 1 - shell::homeRows;
}

bool scrollHome(shell::State& state, bool forward) {
  if (forward) {
    if (state.homeFirst + shell::homeRows >= homeCount(state)) return false;
    ++state.homeFirst;
    state.selection = homeItem(state, state.homeFirst + shell::homeRows - 1);
  } else {
    if (!state.homeFirst) return false;
    state.selection = --state.homeFirst;
  }
  return true;
}

bool openApp(shell::State& state, size_t index) {
  if (state.page != shell::Page::home || index >= homeCount(state)) return false;
  ++state.appGeneration;
  state.selection = index;
  revealSelection(state);
  state.focused = false;

  if (index == shell::chatApp) online::fresh(state.internet);
  if (index == shell::contactsApp) state.contactSelection = 0;
  if (index == shell::extrasApp) state.extraSelection = 0;
  if (index == shell::mapsApp) {
    maps::clear(state.map);
    state.map.action = maps::Action::load;
  }
  if (index == shell::notesApp) {
    state.notebook = {};
    state.notebook.pending = notes::Action::load;
  }
  if (index == shell::phoneApp) state.page = shell::Page::phone;
  else state.page = shell::Page::app;
  if (index == shell::messagesApp) {
    state.sms = {};
    conversations::request(state, shell::SmsRequest::inbox);
  }
  return true;
}

bool openExtra(shell::State& state, size_t row) {
  if (row >= shell::extraCount(state)) return false;
  state.extraSelection = row;
  state.page = kExtras[row].page;
  if (state.page == shell::Page::dice) state.dice = {};
  return true;
}

void closeApp(shell::State& state) {
  ++state.appGeneration;
  state.settingsAction = settings::Item::none;
  state.timeApply = false;
  state.timeFocused = false;
  state.page = shell::Page::home;
}

bool openContactPhone(shell::State& state, bool dial) {
  if (state.contactSelection >= state.contactBook.count ||
      (dial && (!state.voiceAvailable || state.demoContacts))) return false;
  const auto& contact = state.contactBook.entries[state.contactSelection];
  if (!cellular::validPhoneNumber(contact.number)) {
    state.contactMessage = "Invalid phone number";
    return true;
  }
  std::strcpy(state.phone.draft().number, contact.number);
  std::strcpy(state.phoneContactName, contact.name);
  closeApp(state);
  openApp(state, shell::phoneApp);
  state.phoneFeedback = nullptr;
  if (dial) {
    if (!state.preferences.cellularEnabled) {
      state.phoneFeedback = "Cellular is off";
    } else if (state.status.cellular == shell::LinkState::connected) {
      state.phone.request(cellular::PhoneAction::dial, state.appGeneration);
    } else {
      state.phoneFeedback = "Wait for cellular, then press Enter";
    }
  }
  return true;
}

bool goBack(shell::State& state) {
  if (state.page == shell::Page::home) {
    return false;
  }
  if (state.internet.active() && state.page != shell::Page::power &&
      state.page != shell::Page::shutdownConfirm && online::back(state.internet)) return true;
  switch (state.page) {
    case shell::Page::contactForm:
      state.page = state.contactForm.id == 0 ? shell::Page::app : shell::Page::contactDetail;
      state.contactForm = {};
      break;
    case shell::Page::timeForm:
      state.timeApply = state.timeFocused = false;
      state.page = shell::Page::dateTime;
      break;
    case shell::Page::input:
    case shell::Page::touchTest:
    case shell::Page::keyboardTest:
    case shell::Page::cellular:
      state.page = shell::Page::diagnostics;
      break;
    case shell::Page::composeMessage:
    case shell::Page::conversation:
    case shell::Page::messageDelete:
    case shell::Page::messageDetail:
      if (!conversations::back(state)) return false;
      break;
    case shell::Page::contactDelete:
      state.page = shell::Page::contactDetail;
      break;
    case shell::Page::shutdownConfirm:
      state.powerAction = shell::PowerAction::none;
      state.page = shell::Page::power;
      break;
    case shell::Page::power:
      state.powerAction = shell::PowerAction::none;
      state.page = state.shade.inPower ? state.shade.origin : shell::Page::home;
      state.shade.open = state.shade.inPower;
      state.shade.inPower = false;
      return true;
    case shell::Page::phone:
      if (state.phoneContactName[0] != '\0') {
        state.phone.draft().number[0] = '\0';
        state.phoneContactName[0] = '\0';
      }
      closeApp(state);
      break;
    case shell::Page::app:
      if (state.selection == shell::mapsApp) {
        if (maps::back(state.map)) break;
        maps::clear(state.map);
      }
      if (state.selection == shell::notesApp) {
        if (notes::back(state.notebook)) break;
        state.notebook = {};
      }
      closeApp(state);
      break;
    default: state.page = shell::Page::app; break;
  }
  state.focused = false;
  state.contactAction = shell::ContactAction::none;
  state.contactMessage = nullptr;
  state.messageFeedback = nullptr;
  return true;
}

bool overBack(int16_t x, int16_t y) {
  return x >= 0 && x < shell::backRight && y >= shell::backTop && y < shell::backBottom;
}

size_t nextSelection(size_t current, size_t count, char key) {
  if (key == 'w') {
    return current == 0 ? count - 1 : current - 1;
  }
  if (key == 's') {
    return (current + 1) % count;
  }
  return current;
}

bool toggleShade(shell::State& s) {
  using namespace shell;
  if (s.powerAction != PowerAction::none || s.phone.controlsCall() || s.internet.modal()) return false;
  if (s.shade.open) {
    s.shade.open = false;
    if (s.preferences.error == settings::Error::busy) s.preferences.error = settings::Error::none;
    return true;
  }
  switch (s.page) {
    case Page::input: case Page::touchTest: case Page::keyboardTest: case Page::cellular:
    case Page::power: case Page::sleeping: case Page::shutdownConfirm:
    case Page::contactDelete: case Page::messageDelete: return false;
    case Page::composeMessage:
      if (conversations::modal(s)) return false;
      break;
    case Page::app:
      if (s.selection == mapsApp && s.map.screen == maps::Screen::remove) return false;
      if (s.selection == notesApp && (s.notebook.screen == notes::Screen::confirmDelete ||
                                     s.notebook.screen == notes::Screen::confirmDiscard)) return false;
      break;
    default: break;
  }
  s.shade = {};
  s.shade.open = true;
  return true;
}

bool openPower(shell::State& s) {
  s.shade.origin = s.page;
  s.shade.inPower = s.shade.open;
  s.shade.open = false;
  s.page = shell::Page::power;
  s.powerMessage = nullptr;
  return true;
}

bool protectDraft(const shell::State& s) {
  using namespace shell;
  if (!s.shade.inPower) return false;
  switch (s.shade.origin) {
    case Page::composeMessage: case Page::contactForm: case Page::timeForm: return true;
    case Page::app:
      return (s.selection == chatApp && (s.internet.busy || *s.internet.draft)) ||
             (s.selection == notesApp && s.notebook.dirty) ||
             (s.selection == mapsApp && s.map.screen == maps::Screen::editor);
    default: return false;
  }
}

bool activateShade(shell::State& s, shell::ShadeItem item) {
  using shell::ShadeItem;
  s.shade.focus = item;
  switch (item) {
    case ShadeItem::power:
      // Keep the compose service on its page until the pending result arrives.
      if (s.compose.sending || s.compose.sendRequested) {
        s.preferences.error = settings::Error::busy;
        return true;
      }
      return openPower(s);
    case ShadeItem::wifi: s.settingsAction = settings::Item::wifi; break;
    case ShadeItem::bluetooth: s.settingsAction = settings::Item::bluetooth; break;
    case ShadeItem::cellular: s.settingsAction = settings::Item::cellular; break;
    case ShadeItem::data: s.internet.pending = online::Action::toggleData; break;
    case ShadeItem::close: return toggleShade(s);
  }
  return true;
}

bool shadeTap(shell::State& s, int x, int y) {
  using namespace shell;
  if (x >= shadePowerX && x < shadePowerX + shadePowerWidth &&
      y >= shadePowerY && y < shadePowerY + shadePowerHeight)
    return activateShade(s, ShadeItem::power);
  if (x < rowInset || x >= rowInset + rowWidth) return false;
  if (y >= shadeCloseY && y < shadeCloseY + settingsBody)
    return activateShade(s, ShadeItem::close);
  if (s.internet.enabled && y >= 239 && y < 267) return activateShade(s, ShadeItem::data);
  const int dy = y - shadeFirstY;
  if (dy < 0 || dy / shadePitch >= 3 || dy % shadePitch >= shadeHeight) return false;
  return activateShade(s, static_cast<ShadeItem>(1 + dy / shadePitch));
}

bool editText(char* text, size_t& length, size_t capacity, char value) {
  if (value == '\b' && length != 0) {
    text[--length] = '\0';
    return true;
  }
  if (value >= ' ' && value <= '~' && length < capacity - 1) {
    text[length++] = value;
    text[length] = '\0';
    return true;
  }
  return false;
}

void openContactForm(shell::State& state, const contacts::Contact* contact) {
  state.contactForm = {};
  state.contactMessage = nullptr;
  if (contact != nullptr) {
    state.contactForm.id = contact->id;
    std::strcpy(state.contactForm.name, contact->name);
    std::strcpy(state.contactForm.number, contact->number);
  }
  state.page = shell::Page::contactForm;
}

bool formKey(shell::State& state, char value) {
  using shell::ContactField;
  auto& form = state.contactForm;
  if (form.focused) {
    if (value == '\n') {
      form.focused = false;
      form.field = form.field == ContactField::name ? ContactField::number : ContactField::save;
      return true;
    }
    const bool name = form.field == ContactField::name;
    char* text = name ? form.name : form.number;
    size_t length = std::strlen(text);
    if (!editText(text, length, name ? sizeof(form.name) : sizeof(form.number), value)) return false;
    state.contactMessage = nullptr;
    return true;
  }
  if (value == '\n') {
    if (form.field == ContactField::save) {
      state.contactAction = shell::ContactAction::save;
    } else {
      form.focused = true;
    }
    return true;
  }
  const auto field = static_cast<size_t>(form.field);
  form.field = static_cast<ContactField>(nextSelection(field, 3, value));
  return static_cast<size_t>(form.field) != field;
}

void openSetting(shell::State& state, size_t row) {
  state.settingsSelection = row;
  state.controlSelection = 0;
  if (row == shell::settingsCount) state.internet.go(online::Screen::ai);
  else state.page = kSettings[row].page;
}

size_t controls(const shell::State& state) {
  switch (state.page) {
    case shell::Page::radios: return 2;
    case shell::Page::cellularSettings: return state.internet.enabled ? 3 : 2;
    case shell::Page::dateTime: return 2;
    case shell::Page::battery: return 1;
    default: return 0;
  }
}

void activateControl(shell::State& state, size_t row) {
  state.controlSelection = row;
  if (state.internet.enabled && state.page == shell::Page::radios && !row) {
    state.internet.go(online::Screen::wifi);
    if (state.internet.wifiOn) state.internet.pending = online::Action::scan;
    return;
  }
  if (row == 2 && state.internet.enabled) {
    state.internet.go(online::Screen::data);
    return;
  }
  switch (state.page) {
    case shell::Page::cellularSettings:
      state.settingsAction = row ? settings::Item::cellularMessages : settings::Item::cellular;
      break;
    case shell::Page::battery:
      state.settingsAction = settings::Item::batterySaver;
      break;
    case shell::Page::radios:
      state.settingsAction = row ? settings::Item::bluetooth : settings::Item::wifi;
      break;
    case shell::Page::dateTime:
      if (!row) {
        state.automaticTime = !state.automaticTime;
        // Keep the current local anchor while waiting for a fresh notice.
        state.clock.fromNetwork = false;
        state.timeWaiting = false;
        break;
      }
      state.timeField = shell::TimeField::date;
      clocksvc::formatDate(state.status.date, state.dateText);
      if (state.status.time[0] != '-') std::strcpy(state.timeText, state.status.time);
      else state.timeText[0] = '\0';
      state.timeFocused = false;
      state.timeMessage = nullptr;
      state.page = shell::Page::timeForm;
      break;
    default: break;
  }
}

bool controlTap(shell::State& state, int16_t y) {
  using namespace shell;
  auto hit = [y](int top) { return y >= top && y < top + settingsBody; };
  if (state.internet.enabled && state.page == Page::cellularSettings && hit(263)) {
    activateControl(state, 2);
    return true;
  }
  switch (state.page) {
    case Page::cellularSettings:
      if (!hit(cellularToggleY) && !hit(smsToggleY)) return false;
      activateControl(state, hit(smsToggleY));
      return true;
    case Page::battery:
      if (!hit(saverToggleY)) return false;
      break;
    case Page::radios: {
      const int height = state.internet.enabled ? radioRowHeight : settingsBody;
      if (y >= wifiToggleY && y < wifiToggleY + height) activateControl(state, 0);
      else if (y >= bluetoothToggleY && y < bluetoothToggleY + height) activateControl(state, 1);
      else return false;
      return true;
    }
    case Page::dateTime:
      if (!hit(automaticToggleY) && !hit(editTimeY)) return false;
      activateControl(state, hit(editTimeY));
      return true;
    default: return false;
  }
  activateControl(state, 0);
  return true;
}

void focusTime(shell::State& state, shell::TimeField field) {
  state.timeField = field;
  state.timeFocused = true;
  state.replaceField = true;
  state.timeMessage = nullptr;
}

bool timeKey(shell::State& state, char value) {
  using shell::TimeField;
  if (state.timeFocused) {
    const bool date = state.timeField == TimeField::date;
    if (value == '\n') {
      state.timeFocused = false;
      state.timeField = date ? TimeField::entry : TimeField::apply;
      return true;
    }
    char* field = date ? state.dateText : state.timeText;
    size_t length = std::strlen(field);
    const char separator = date ? '/' : ':';
    if (value == '\b') {
      if (!length) return false;
      field[--length] = '\0';
      if (length && field[length - 1] == separator) field[--length] = '\0';
    } else {
      if (value < '0' || value > '9') return false;
      if (state.replaceField) length = 0;
      if (length >= (date ? sizeof(state.dateText) : sizeof(state.timeText)) - 1) return false;
      if (length == 2 || (date && length == 5)) field[length++] = separator;
      field[length++] = value;
      field[length] = '\0';
    }
    state.replaceField = false;
    state.timeMessage = nullptr;
    return true;
  }
  if (value == '\n') {
    if (state.timeField == TimeField::apply) state.timeApply = true;
    else focusTime(state, state.timeField);
    return true;
  }
  const auto before = static_cast<size_t>(state.timeField);
  state.timeField = static_cast<TimeField>(nextSelection(before, 3, value));
  return static_cast<size_t>(state.timeField) != before;
}

bool openContactCompose(shell::State& state) {
  if (state.demoMessages || state.contactSelection >= state.contactBook.count) return false;
  if (state.historyResult == messages::LoadResult::error) {
    state.contactMessage = "Message history unavailable";
    return true;
  }
  state.sms = {};
  conversations::open(state, state.contactBook.entries[state.contactSelection].number, true);
  return true;
}

bool onRow(int16_t y, int16_t top) {
  return y >= top && y < top + shell::rowBodyHeight;
}

bool appOpen(const shell::State& state, size_t index) {
  return state.page == shell::Page::app && state.selection == index;
}
}

namespace shell {

bool acceptsComposeCompletion(const State& state) {
  return state.page == Page::composeMessage && state.compose.sending &&
         state.compose.sendGeneration == state.appGeneration;
}

void applyTime(State& state, uint64_t nowMs) {
  state.timeApply = false;
  state.timeFocused = false;
  clocksvc::Clock next;
  clocksvc::Date date{};
  // Time-only entry is valid until a real calendar date is known.
  if ((state.dateText[0] || state.status.date.year) && !clocksvc::parseDate(state.dateText, date)) {
    state.timeMessage = "Invalid date (DD/MM/YYYY)";
    state.timeField = TimeField::date;
    return;
  }
  if (!clocksvc::setTime(next, state.timeText, nowMs)) {
    state.timeMessage = "Enter a time from 00:00 to 23:59";
    state.timeField = TimeField::entry;
    return;
  }
  next.date = date;
  state.clock = next;
  state.automaticTime = state.timeWaiting = false;
  state.timeMessage = nullptr;
  state.page = Page::dateTime;
}

void start(State& state, bool (*modemProbe)()) {
  maps::clear(state);
  if (modemProbe != nullptr) {
    state.modem = modemProbe() ? StartupOutcome::ready : StartupOutcome::failed;
  }
}

const messages::Message& messageAt(const State& state, size_t row) {
  return state.history->entries[state.sms.slots[row]];
}

const char* callerName(const State& state) {
  if (state.contactsResult != contacts::LoadResult::ready || !*state.phone.peer()) return nullptr;
  char number[cellular::phoneNumberCapacity]{};
  size_t length = 0;
  const char* peer = state.phone.peer();
  if (*peer == '+') number[length++] = *peer++;
  for (const char* p = peer; *p; ++p) {
    if (*p == ' ' || *p == '-') continue;
    if (*p < '0' || *p > '9') return nullptr;
    number[length++] = *p;
  }
  // Older books may contain duplicate rows. If all best matches share
  // a name it is safe to show that name without changing any contacts.
  auto best = contacts::NumberMatch::none;
  const char* name = nullptr;
  bool ambiguous = false;
  for (size_t i = 0; i < state.contactBook.count; ++i) {
    const auto& entry = state.contactBook.entries[i];
    const auto match = contacts::matchNumber(number, entry.number);
    if (match > best) {
      best = match;
      name = entry.name;
      ambiguous = false;
    } else if (match == best && name && std::strcmp(name, entry.name)) {
      ambiguous = true;
    }
  }
  return ambiguous ? nullptr : name;
}

const char* addressLabel(const State& state, const char* address) {
  if (state.contactsResult == contacts::LoadResult::error) return "Private number";
  for (size_t i = 0; i < state.contactBook.count; ++i) {
    const auto& contact = state.contactBook.entries[i];
    if (!std::strcmp(contact.number, address)) return contact.name;
  }
  // A different spelling must never redirect a reply or join two threads.
  // Conceal plausible national/international variants without guessing a name.
  const char* digits = address + (*address == '+');
  const size_t length = std::strlen(digits);
  for (size_t i = 0; i < state.contactBook.count; ++i) {
    const auto* number = state.contactBook.entries[i].number;
    if ((*number == '+') == (*address == '+')) continue;
    const char* saved = number + (*number == '+');
    const size_t n = std::strlen(saved);
    const size_t common = n < length ? n : length;
    if ((n == length || common >= 7) && !std::strcmp(saved + n - common, digits + length - common))
      return "Private number";
  }
  return address;
}

const char* messageAddressLabel(const State& state, const messages::Message& message) {
  return addressLabel(state, message.address);
}

void refreshLegacy(State& state) {
  if (state.historyResult == messages::LoadResult::error) {
    state.sms.request = SmsRequest::none;
    return;
  }
  apps::ConversationIndex<messages::maxEntries> index;
  if (state.history) {
    for (size_t i = 0; i < state.history->count; ++i)
      index.add(i + 1, state.history->entries[i]);
  }
  index.finish();
  index.project(state, state.sms.slots);
}

void sentMessage(State& state) {
  std::strcpy(state.sms.peer, state.compose.recipient);
  state.compose = {};
  state.page = Page::conversation;
  state.sms.request = SmsRequest::latest;
  if (!state.recordStore) refreshLegacy(state);
}

DisplayedSms displayedMessages(const State& s) {
  DisplayedSms shown;
  if (s.shade.open || !s.recordStore || s.phone.controlsCall() || s.messageFeedback || !s.history) return shown;
  if (s.page == Page::conversation) {
    for (size_t i = 0; i < s.sms.visible; ++i) {
      const auto& entry = messageAt(s, i);
      if (entry.unread && !conversations::clipped(entry.body)) shown.ids[i] = s.sms.ids[i];
    }
  } else if (s.page == Page::messageDetail && s.sms.inWindow(s.sms.position)) {
    const auto& entry = conversations::current(s);
    if (entry.unread && !entry.body[messageOffset(entry.body, s.messagePage + 1)])
      shown.ids[0] = s.sms.ids[s.sms.position - s.sms.first];
  }
  return shown;
}

size_t messageOffset(const char* body, size_t page) {
  unsigned line = 0;
  unsigned column = 0;
  size_t index = 0;
  while (body[index] != '\0' && page != 0) {
    const auto byte = static_cast<uint8_t>(body[index]);
    if (byte != '\r' && (byte & 0xc0) != 0x80) {
      if (byte == '\n' || column == messageColumns) {
        column = 0;
        if (++line == messageRows) {
          if (--page == 0) return index + (byte == '\n');
          line = 0;
        }
      }
      if (byte != '\n') ++column;
    }
    ++index;
  }
  return index;
}

size_t contactPageStart(const State& state) {
  return state.contactSelection / contactsPerPage * contactsPerPage;
}

const char* appName(size_t index) {
  return kApps[index];
}

const char* extraName(size_t index) {
  return kExtras[index].name;
}

const char* settingsName(size_t index) {
  return kSettings[index].name;
}

const char* diagnosticName(size_t index) {
  return apps::kDiagnostics[index];
}

const char* pageName(const State& state) {
  if (state.shade.open) return "Notification shade";
  switch (state.page) {
    case Page::home: return "Home";
    case Page::app: return appName(state.selection);
    case Page::dice: return extraName(diceExtra);
    case Page::gadget: return extraName(gadgetExtra);
    case Page::input: return diagnosticName(2);
    case Page::touchTest: return diagnosticName(0);
    case Page::keyboardTest: return diagnosticName(1);
    case Page::power: return "Power";
    case Page::shutdownConfirm: return "Shut down";
    case Page::sleeping: return "Sleep";
    case Page::contactDetail: return "Contact";
    case Page::contactForm: return state.contactForm.id == 0 ? "New contact" : "Edit contact";
    case Page::contactDelete: return "Delete contact";
    case Page::cellular: return diagnosticName(3);
    case Page::conversation: return "Conversation";
    case Page::messageDetail: return "Message";
    case Page::messageDelete: return "Delete message";
    case Page::timeForm: return "Edit date & time";
    case Page::cellularSettings:
    case Page::radios:
    case Page::battery:
    case Page::dateTime:
    case Page::statistics:
    case Page::diagnostics:
      for (const auto& destination : kSettings)
        if (state.page == destination.page) return destination.name;
      break;
    case Page::composeMessage: return "New SMS";
    case Page::phone: return "Phone";
  }
  return "";
}

bool key(State& state, char value) {
  state.homePress.pending = false;
  using cellular::PhoneAction;
  if (state.phone.controlsCall()) {
    if (value == '\n' && state.phone.overlay() == cellular::PhoneOverlay::ringing) {
      return state.phone.request(PhoneAction::answer, state.appGeneration);
    }
    const auto end = state.phone.overlay() == cellular::PhoneOverlay::ringing
                         ? PhoneAction::reject : PhoneAction::hangup;
    return value == '\b' && state.phone.request(end, state.appGeneration);
  }
  if (state.shade.open) {
    if (value == '\b' || value == '\x1b') return toggleShade(state);
    if (value == '\n') return activateShade(state, state.shade.focus);
    const auto old = static_cast<size_t>(state.shade.focus);
    const bool data = state.internet.enabled;
    const size_t pos = data && old >= 4 ? 9 - old : old;
    const size_t next = nextSelection(pos, 5 + data, value);
    state.shade.focus = static_cast<ShadeItem>(data && next >= 4 ? 9 - next : next);
    return static_cast<size_t>(state.shade.focus) != old;
  }
  if (state.internet.active() && state.page != Page::power && state.page != Page::shutdownConfirm) {
    auto& m = state.internet;
    if (value == 27) return goBack(state);
    if (value == '\b' && m.screen == online::Screen::recent && !*m.draft) {
      m.go(online::Screen::chat);
      return goBack(state);
    }
    if (value == '\b' && m.screen == online::Screen::chat && !*m.draft && !m.busy && !m.reading) {
      m.go(online::Screen::recent);
      return true;
    }
    if (online::key(m, value)) return true;
    return value == '\b' && goBack(state);
  }
  if (appOpen(state, mapsApp)) {
    const auto& map = state.map;
    if (value == '\x1b' || (value == '\b' && !(map.typing && *map.text) &&
        !(map.screen == maps::Screen::editor && *map.label))) return goBack(state);
    return maps::key(state.map, value);
  }
  if (appOpen(state, notesApp)) {
    if (value == '\x1b' || (value == '\b' && !state.notebook.typing())) return goBack(state);
    return notes::key(state.notebook, value);
  }
  if (state.focused) {
    if (value == '\n') {
      state.focused = false;
      return true;
    }
    return editText(state.text, state.length, sizeof(state.text), value);
  }
  if (value == '\x1b' && (conversations::active(state) || state.page == Page::timeForm))
    return goBack(state);
  if (value == '\b' && !(state.page == Page::contactForm && state.contactForm.focused) &&
      !(state.page == Page::timeForm && state.timeFocused) &&
      !(state.page == Page::composeMessage && state.compose.focused)) {
    return goBack(state);
  }
  if (conversations::active(state)) return conversations::key(state, value);
  if (state.page == Page::dice) {
    if ((value != '\n' && value != ' ') || !state.phone.touchReady()) return false;
    state.dice.pending = true;
    return true;
  }
  if (appOpen(state, extrasApp)) {
    if (value == '\n') return openExtra(state, state.extraSelection);
    const size_t before = state.extraSelection;
    state.extraSelection = nextSelection(before, extraCount(state), value);
    return state.extraSelection != before;
  }
  if (state.page == Page::contactForm) {
    return formKey(state, value);
  }
  if (state.page == Page::timeForm) {
    return timeKey(state, value);
  }
  if (state.page == Page::phone) {
    auto& draft = state.phone.draft();
    if (value == '\n') {
      if (cellular::validPhoneNumber(draft.number)) {
        state.phone.request(cellular::PhoneAction::dial, state.appGeneration);
        return true;
      }
      return false;
    }
    if (value == '\b') {
      size_t length = std::strlen(draft.number);
      if (length == 0) return false;
      draft.number[length - 1] = '\0';
      return true;
    }
    if (state.phoneContactName[0] != '\0') {
      draft.number[0] = '\0';
      state.phoneContactName[0] = '\0';
    }
    size_t length = std::strlen(draft.number);
    if (length + 1 < sizeof(draft.number)) {
      draft.number[length] = value;
      draft.number[length + 1] = '\0';
      return true;
    }
  }
  if (state.page == Page::contactDetail) {
    if (value == '\n' || value == 'c') return openContactPhone(state, value == 'c');
    if (value == 'm') return openContactCompose(state);
    if (value == 'e') {
      openContactForm(state, &state.contactBook.entries[state.contactSelection]);
      return true;
    }
    if (value == 'd') {
      state.page = Page::contactDelete;
      return true;
    }
    return false;
  }
  if (state.page == Page::contactDelete) {
    if (value == '\n') {
      state.contactAction = ContactAction::remove;
      return true;
    }
    return false;
  }
  if (state.page == Page::input) {
    if (value != '\n') {
      return false;
    }
    state.focused = true;
    return true;
  }

  if (const size_t count = controls(state)) {
    if (value == '\n') {
      activateControl(state, state.controlSelection);
      return true;
    }
    const size_t before = state.controlSelection;
    state.controlSelection = nextSelection(before, count, value);
    return state.controlSelection != before;
  }
  if (appOpen(state, settingsApp)) {
    if (value == '\n') {
      openSetting(state, state.settingsSelection);
      return true;
    }
    const size_t before = state.settingsSelection;
    state.settingsSelection = nextSelection(before, settingsCount + state.internet.enabled, value);
    return before != state.settingsSelection;
  }

  if (appOpen(state, contactsApp) && state.contactsResult != contacts::LoadResult::error &&
      value == 'n') {
    openContactForm(state, nullptr);
    return true;
  }
  if (appOpen(state, contactsApp) && state.contactsResult == contacts::LoadResult::ready) {
    if (value == '\n') {
      state.page = Page::contactDetail;
      return true;
    }
    const size_t before = state.contactSelection;
    state.contactSelection = nextSelection(before, state.contactBook.count, value);
    return before != state.contactSelection;
  }

  if (state.page == Page::diagnostics) {
    if (value == '\n') {
      apps::openDiagnostic(state, state.diagnosticSelection);
      return true;
    }
    const size_t before = state.diagnosticSelection;
    state.diagnosticSelection = nextSelection(before, diagnosticCount, value);
    return before != state.diagnosticSelection;
  }

  if (state.page != Page::home) {
    return false;
  }
  if (value == 'q') return toggleShade(state);
  if (value == 'p') return openPower(state);
  if (value == '\n') return openApp(state, state.selection);
  const size_t before = state.selection;
  state.selection = homeItem(state, nextSelection(homeItem(state, before), homeCount(state), value));
  revealSelection(state);
  return before != state.selection;
}

bool tap(State& state, int16_t x, int16_t y) {
  if (!state.phone.touchReady()) return false;
  if (state.phone.controlsCall()) {
    if (state.phone.overlay() != cellular::PhoneOverlay::ringing ||
        y < callButtonY || y >= callButtonY + callButtonHeight) return false;
    if (x >= acceptX && x < acceptX + callButtonWidth) return key(state, '\n');
    if (x >= declineX && x < declineX + callButtonWidth) return key(state, '\b');
    return false;
  }
  if (x < 0 || x >= 240 || y < 0 || y >= 320) return false;
  if (y < 32) return toggleShade(state);
  if (state.shade.open) return shadeTap(state, x, y);
  if (state.page == Page::home &&
      y >= homeArrowY && y < homeArrowY + homeArrowSize) {
    if (x >= homeUpX && x < homeUpX + homeArrowSize) return scrollHome(state, false);
    if (x >= homeDownX && x < homeDownX + homeArrowSize) return scrollHome(state, true);
  }
  if (state.page != Page::home && overBack(x, y)) {
    return goBack(state);
  }
  if (state.internet.active() && state.page != Page::power && state.page != Page::shutdownConfirm)
    return online::tap(state.internet, x, y);
  if (conversations::active(state)) return conversations::tap(state, x, y);
  if (appOpen(state, mapsApp)) return maps::tap(state.map, x, y);
  if (appOpen(state, notesApp)) return notes::tap(state.notebook, x, y);
  if (state.page == Page::dice) return dice::hit(x, y) && key(state, '\n');
  if (state.page == Page::input) {
    const bool nextFocus = x >= rowInset && x < rowInset + rowWidth &&
                           y >= inputTop && y < inputBottom;
    const bool changed = state.focused != nextFocus;
    state.focused = nextFocus;
    return changed;
  }
  if (x < rowInset || x >= rowInset + rowWidth || y < firstRowY) {
    return false;
  }
  if (state.page == Page::power || state.page == Page::shutdownConfirm) {
    if (protectDraft(state) && (onRow(y, powerFirstY) || onRow(y, powerSecondY))) {
      state.powerMessage = "Finish editing first";
      return true;
    }
    if (y >= powerFirstY && y < powerFirstY + rowBodyHeight) {
      state.powerAction = state.page == Page::power ? PowerAction::sleep : PowerAction::shutdown;
      return true;
    }
    if (y >= powerSecondY && y < powerSecondY + rowBodyHeight) {
      state.page = state.page == Page::power ? Page::shutdownConfirm : Page::power;
      return true;
    }
    return false;
  }
  if (state.page == Page::contactForm) {
    if (onRow(y, contactSaveY)) {
      state.contactAction = ContactAction::save;
      return true;
    }
    if (onRow(y, contactNameY) || onRow(y, contactNumberY)) {
      state.contactForm.field = onRow(y, contactNameY) ? ContactField::name : ContactField::number;
      state.contactForm.focused = true;
      return true;
    }
    return false;
  }
  if (state.page == Page::timeForm) {
    auto hit = [y](int top) { return y >= top && y < top + settingsBody; };
    if (hit(dateEntryY)) focusTime(state, TimeField::date);
    else if (hit(timeEntryY)) focusTime(state, TimeField::entry);
    else if (hit(timeApplyY)) state.timeApply = true;
    else return false;
    return true;
  }
  if (controls(state)) return controlTap(state, y);
  if (state.page == Page::contactDetail) {
    if (onRow(y, contactMessageY)) return openContactCompose(state);
    if (onRow(y, contactCallY)) return openContactPhone(state, true);
    if (onRow(y, powerFirstY)) {
      openContactForm(state, &state.contactBook.entries[state.contactSelection]);
      return true;
    }
    if (onRow(y, powerSecondY)) {
      state.page = Page::contactDelete;
      return true;
    }
    return false;
  }
  if (state.page == Page::contactDelete) {
    if (onRow(y, powerFirstY)) {
      state.contactAction = ContactAction::remove;
      return true;
    }
    return onRow(y, powerSecondY) && goBack(state);
  }
  if (appOpen(state, contactsApp) && state.contactsResult != contacts::LoadResult::error &&
      y >= contactsNavTop && y < contactsNavTop + 28) {
    if (x >= 82 && x < 158) {
      openContactForm(state, nullptr);
      return true;
    }
    const size_t start = contactPageStart(state);
    if (x < 82 && start >= contactsPerPage) {
      state.contactSelection = start - contactsPerPage;
      return true;
    }
    if (x >= 158 && start + contactsPerPage < state.contactBook.count) {
      state.contactSelection = start + contactsPerPage;
      return true;
    }
    return false;
  }

  const int16_t rowY = y - firstRowY;
  if (state.page == Page::home)
    return rowY / homeRowHeight < int(homeRows) && rowY % homeRowHeight < homeRowBody &&
           openApp(state, homeItem(state, state.homeFirst + rowY / homeRowHeight));
  if (appOpen(state, extrasApp))
    return rowY % extraPitch < extraBody && openExtra(state, rowY / extraPitch);
  if (appOpen(state, settingsApp) || state.page == Page::diagnostics) {
    const bool diagnostics = state.page == Page::diagnostics;
    const int pitch = diagnostics ? settingsPitch : settingsStep(state);
    const size_t row = rowY / pitch;
    if (rowY % pitch >= settingsBody || row >= (diagnostics ? diagnosticCount : settingsCount + state.internet.enabled))
      return false;
    if (diagnostics) apps::openDiagnostic(state, row);
    else openSetting(state, row);
    return true;
  }
  const size_t row = rowY / rowHeight;
  if (rowY % rowHeight >= rowBodyHeight) return false;
  if (appOpen(state, contactsApp) && state.contactsResult == contacts::LoadResult::ready &&
      row < contactsPerPage && contactPageStart(state) + row < state.contactBook.count) {
    state.contactSelection = contactPageStart(state) + row;
    state.page = Page::contactDetail;
    return true;
  }
  return false;
}

bool touchEvent(State& state, int16_t x, int16_t y, bool down) {
  const bool changed = down != state.touchDown;
  const bool newPress = down && changed;
  state.touchDown = down;
  auto& press = state.homePress;
  const bool wifiList = state.page == Page::radios && state.internet.screen == online::Screen::wifi;
  const bool list = (state.page == Page::home || wifiList) &&
                    !state.shade.open && !state.phone.controlsCall() && state.phone.touchReady();
  if (!list || newPress) press.pending = false;
  if (!state.phone.touchReady()) return false;
  // Lists delay activation until release. The CST66xx lift coordinates
  // can be zero, so a tap uses the press and a swipe uses live samples.
  const bool inList = wifiList ? (y >= online::wifi::listY && y < online::wifi::footerY)
                               : (y >= firstRowY && y < 320);
  if (list && newPress && inList && x >= 0 && x < 240) {
    press.x = x;
    press.y = y;
    press.pending = true;
    press.moved = false;
    return false;
  }
  if (press.pending) {
    if (!down) {
      press.pending = false;
      return changed && !press.moved && tap(state, press.x, press.y);
    }
    const int dx = x > press.x ? x - press.x : press.x - x;
    const int dy = y > press.y ? y - press.y : press.y - y;
    if (dx > 8 || dy > 8) press.moved = true;
    if (dy < 24 || dy <= dx) return false;
    press.pending = false;  // One e-paper update at most per gesture, even at a boundary.
    if (wifiList) return online::pageNetworks(state.internet, y < press.y);
    return scrollHome(state, y < press.y);
  }
  if (state.phone.controlsCall()) return newPress && tap(state, x, y);
  if (state.shade.open) return newPress && tap(state, x, y);
  if (newPress && state.page != Page::home && overBack(x, y)) {
    return goBack(state);
  }
  if (state.page == Page::touchTest) {
    const bool moved = down && (!state.touchSeen || x != state.touchX || y != state.touchY);
    if (down) {
      state.touchX = x;
      state.touchY = y;
      state.touchSeen = true;
    }
    return state.touchSeen && (changed || moved);
  }
  return newPress && tap(state, x, y);
}

bool keyboardEvent(State& state, uint8_t code, char value, bool down) {
  if (state.phone.controlsCall() || state.page != Page::keyboardTest) {
    return down && key(state, value);
  }
  if (down && value == '\b') {
    return goBack(state);
  }
  state.keyCode = code;
  state.keyValue = value;
  state.keyDown = down;
  return true;
}

}
