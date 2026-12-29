#pragma once

#include <stddef.h>
#include <stdint.h>

#include "../online/model.h"
#include "../apps/dice.h"
#include "../apps/gadget.h"
#include "../apps/notes.h"
#include "../maps/model.h"
#include "statistics.h"
#include "status.h"
#include "../cellular/cellular.h"
#include "../contacts/contacts.h"
#include "../power/battery.h"
#include "../messages/history.h"
#include "../cellular/phone_state.h"
#include "../settings/settings.h"

namespace shell {
enum class Page {
  home, app, input, touchTest, keyboardTest, power, shutdownConfirm, sleeping, contactDetail, contactForm, contactDelete,
  cellular, messageDetail, messageDelete, timeForm, composeMessage, phone, conversation,
  cellularSettings, radios, battery, dateTime, statistics, diagnostics, dice, gadget
};
enum class StartupOutcome { deferred, ready, failed };
enum class PowerAction { none, sleep, shutdown };
enum class PowerFace : uint8_t { pip, alpine, orbit, count };
enum class ContactAction { none, save, remove };
enum class SmsRequest { none, inbox, listMove, returnToList, open, move, latest, firstUnread };
enum class ComposeMode { address, writing, discard, uncertain, resend };
constexpr size_t messagesPerPage = 4;
constexpr size_t threadRows = 3;
constexpr size_t noUnread = 0xffff;
struct DisplayedSms {
  uint32_t ids[threadRows]{};
};

// Only screen-sized metadata travels with the panel snapshot.
struct ConversationView {
  SmsRequest request = SmsRequest::none;
  char peer[messages::addressCapacity]{};
  size_t listIndex = 0, conversations = 0;
  size_t position = 0, count = 0;
  size_t first = 0, visible = 0;
  size_t firstUnread = noUnread, divider = noUnread, dividerCount = 0;
  size_t unread = 0;
  uint32_t ids[messagesPerPage]{};
  uint16_t badges[messagesPerPage]{};
  uint8_t slots[messagesPerPage]{};
  bool fromContact = false;
  bool confirm = false;
  bool inWindow(size_t index) const { return index >= first && index - first < visible; }
};
enum class ContactField { name, number, save };
enum class TimeField { date, entry, apply };
enum class ComposeField { recipient, body, send };

struct ComposeForm {
  char recipient[messages::addressCapacity]{};
  ComposeMode mode = ComposeMode::address;
  bool reply = false;
  bool confirm = false;
  bool retryRisk = false;
  bool newArrival = false;
  char context[35]{};
  char body[161]{};
  ComposeField field = ComposeField::recipient;
  bool focused = false;
  uint32_t sendGeneration = 0;
  bool sendRequested = false;
  bool sending = false;
  const char* feedback = nullptr;
};

struct ContactForm {
  uint32_t id = 0;
  char name[contacts::nameCapacity]{};
  char number[contacts::numberCapacity]{};
  ContactField field = ContactField::name;
  bool focused = false;
};

constexpr size_t appCount = 7;
constexpr size_t homeRows = 6;
constexpr int16_t homeUpX = 154, homeDownX = 193, homeArrowY = 36, homeArrowSize = 35;
constexpr size_t messagesApp = 0;
constexpr size_t contactsApp = 1;
constexpr size_t settingsApp = 2;
constexpr size_t phoneApp = 3;
constexpr size_t notesApp = 4;
constexpr size_t mapsApp = 5;
constexpr size_t extrasApp = 6;
constexpr size_t chatApp = 7;
constexpr size_t diceExtra = 0, gadgetExtra = 1;
constexpr size_t diagnosticCount = 4;
constexpr size_t settingsCount = 6;
constexpr size_t contactsPerPage = 5;
constexpr unsigned messageColumns = 36;
constexpr unsigned messageRows = 12;
constexpr int16_t firstRowY = 77;
constexpr int16_t homeRowHeight = 42;
constexpr int16_t homeRowBody = 32;
constexpr int16_t settingsPitch = 37;
constexpr int16_t settingsBody = 32;
constexpr int16_t extraPitch = 64, extraBody = 56;
static_assert(firstRowY + (settingsCount - 1) * settingsPitch + settingsBody <= 300, "Settings footer");
static_assert(firstRowY + (homeRows - 1) * homeRowHeight + homeRowBody <= 320, "Home overflow");
constexpr int16_t rowHeight = 40;
constexpr int16_t rowInset = 12;
constexpr int16_t rowWidth = 216;
constexpr int16_t callButtonY = 216, callButtonHeight = 68, callButtonWidth = 102;
constexpr int16_t acceptX = rowInset, declineX = rowInset + rowWidth - callButtonWidth;
constexpr int16_t rowBodyHeight = 34;
constexpr int16_t backTop = 35;
constexpr int16_t backBottom = 71;
constexpr int16_t backRight = 78;
constexpr int16_t inputTop = 107;
constexpr int16_t inputBottom = 151;
constexpr int16_t shadePowerX = 166, shadePowerY = 39;
constexpr int16_t shadePowerWidth = 62, shadePowerHeight = 36;
constexpr int16_t shadeFirstY = 102, shadePitch = 46, shadeHeight = 40;
constexpr int16_t shadeCloseY = 284;
enum class ShadeItem { power, wifi, bluetooth, cellular, close, data };
struct Shade {
  bool open = false;
  ShadeItem focus = ShadeItem::wifi;
  bool inPower = false;
  Page origin = Page::home;
};
constexpr int16_t powerFirstY = 164;
constexpr int16_t powerSecondY = 211;
constexpr int16_t contactsNavTop = 280;
constexpr int16_t contactNameY = 96;
constexpr int16_t contactNumberY = 153;
constexpr int16_t contactSaveY = 210;
constexpr int16_t contactMessageY = 117;
constexpr int16_t contactCallY = 258;
constexpr int16_t dateEntryY = 99;
constexpr int16_t timeEntryY = 164;
constexpr int16_t timeApplyY = 218;
constexpr int16_t cellularToggleY = 185, smsToggleY = 224;
constexpr int16_t wifiToggleY = 77, bluetoothToggleY = 147, radioRowHeight = 60;
constexpr int16_t saverToggleY = 180;
constexpr int16_t automaticToggleY = 195, editTimeY = 232;

struct State {
  Page page = Page::home;
  Shade shade;
  bool cellularStopping = false;
  bool retryNetworkTime = false;
  size_t selection = 0;
  size_t homeFirst = 0;
  struct HomePress {
    int16_t x = 0, y = 0;
    bool pending = false, moved = false;
  } homePress;
  uint32_t appGeneration = 0;
  size_t diagnosticSelection = 2;
  bool focused = false;
  char text[25]{};
  size_t length = 0;
  StatusSnapshot status;
  StatisticsSnapshot statistics;
  StartupOutcome modem = StartupOutcome::deferred;
  bool keyboardAvailable = false;
  bool touchAvailable = false;
  int16_t touchX = 0;
  int16_t touchY = 0;
  bool touchSeen = false;
  bool touchDown = false;
  uint8_t keyCode = 0;
  char keyValue = 0;
  bool keyDown = false;
  power::Battery battery;
  cellular::Snapshot cellular;
  clocksvc::Clock clock;
  bool timeWaiting = false;
  bool automaticTime = true;
  PowerAction powerAction = PowerAction::none;
  PowerFace powerFace = PowerFace::pip;
  const char* powerMessage = nullptr;
  settings::State preferences;
  size_t settingsSelection = 0;
  size_t controlSelection = 0;
  settings::Item settingsAction = settings::Item::none;
  contacts::Book contactBook;
  contacts::LoadResult contactsResult = contacts::LoadResult::empty;
  size_t contactSelection = 0;
  bool demoContacts = false;
  const messages::History* history = nullptr;
  messages::LoadResult historyResult = messages::LoadResult::empty;
  ConversationView sms;
  DisplayedSms displayed;
  bool recordStore = false;
  uint32_t deleteId = 0;
  size_t messagePage = 0;
  size_t messageTotal = 0;
  uint32_t unreadCount = 0;
  const char* messageFeedback = nullptr;
  bool demoMessages = false;
  online::Model internet;
  notes::State notebook;
  size_t extraSelection = 0;
  dice::State dice;
  gadget::View gadget;
  maps::State map;
  ContactForm contactForm;
  ContactAction contactAction = ContactAction::none;
  const char* contactMessage = nullptr;
  TimeField timeField = TimeField::date;
  char dateText[clocksvc::dateCapacity]{};
  char timeText[clocksvc::textCapacity]{};
  bool replaceField = false;
  bool timeFocused = false;
  bool timeApply = false;
  const char* timeMessage = nullptr;
  ComposeForm compose;
  cellular::PhoneState phone;
  char phoneContactName[contacts::nameCapacity]{};
  bool voiceAvailable = false;
  const char* phoneFeedback = nullptr;
};

// Keep the original app IDs and route table on builds without internet.
inline size_t homeCount(const State& s) { return appCount + s.internet.enabled; }
// The two final entries exchange positions. The mapping works in both directions.
inline size_t homeItem(const State& s, size_t i) {
  if (!s.internet.enabled) return i;
  return i == extrasApp ? chatApp : i == chatApp ? extrasApp : i;
}
inline int settingsStep(const State& s) { return s.internet.enabled ? 33 : settingsPitch; }
inline size_t extraCount(const State& state) {
  return state.gadget.supported ? gadgetExtra + 1 : diceExtra + 1;
}

inline bool gadgetOpen(const State& state) {
  return state.page == Page::gadget && state.gadget.supported;
}

void start(State& state, bool (*modemProbe)());
void applyTime(State& state, uint64_t nowMs);
bool updateStatus(State& state, uint64_t nowMs);
contacts::ChangeResult applyContactAction(State& state, const char* key);
const messages::Message& messageAt(const State& state, size_t index);
const char* messageAddressLabel(const State& state, const messages::Message& message);
const char* addressLabel(const State& state, const char* address);
const char* callerName(const State& state);
void refreshLegacy(State& state);
void sentMessage(State& state);
DisplayedSms displayedMessages(const State& state);
size_t messageOffset(const char* body, size_t page);
size_t contactPageStart(const State& state);
const char* appName(size_t index);
const char* extraName(size_t index);
const char* settingsName(size_t index);
const char* diagnosticName(size_t index);
const char* pageName(const State& state);
bool acceptsComposeCompletion(const State& state);
bool key(State& state, char value);
bool tap(State& state, int16_t x, int16_t y);
bool touchEvent(State& state, int16_t x, int16_t y, bool down);
bool keyboardEvent(State& state, uint8_t code, char value, bool down);
}
