#include "diagnostics/provider.h"
#include "apps/entry.h"
#include "apps/history.h"
#include <Arduino.h>
#include "platform/console.h"
#include "apps/phone.h"
#include "apps/telephony.h"
#include "apps/compose.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "platform/i2c_bus.h"
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#if defined(ATLAS_LITTLEFS_PRODUCTION)
#include "platform/record_mount.h"
#include "platforms/common/posix/record_files.h"
#include "records/migration.h"
#include "cellular/call_state.h"
#include "records/sms_records.h"
#include "messages/sms_service.h"
#include "records/store.h"
#include "records/tombstones.h"
#endif
#include <esp_sleep.h>
#include <freertos/task.h>
#include <esp_system.h>
#include <esp_timer.h>

#include "diagnostics/crash_report.h"
#include "diagnostics/crash_store.h"
#include "diagnostics/log.h"
#include "diagnostics/runtime_metrics.h"
#ifdef ATLAS_PSRAM_PROBE
#include "diagnostics/psram_probe.h"
#endif
#include "platform/board.h"
#include "platform/cellular_board.h"
#include "cellular/wake_reconciliation.h"
#include "platform/keyboard.h"
#ifdef ATLAS_USB_GADGET
#include "platform/gadget_usb.h"
#include "apps/gadget_app.h"
#endif
#include "platform/nvs_store.h"
#include "power/quiesce.h"
#include "platform/power_board.h"
#include "platform/radio_board.h"
#include "platform/touch.h"
#include "shell/input_dispatch.h"
#include "shell/shell.h"
#include "shell/render_worker.h"
#include "os/power_coordinator.h"

namespace {
// Keep the existing bench serial protocol and USB TX behavior available.
#if defined(ATLAS_BENCH_FIXTURES) || defined(ATLAS_POWER_BENCH) || \
    defined(ATLAS_SETTINGS_BENCH) || defined(ATLAS_CONTACTS_BENCH) || defined(ATLAS_SMS_BENCH)
constexpr bool kStructuredLogging = false;
#else
constexpr bool kStructuredLogging = true;
#endif
#if defined(ATLAS_CRASH_BENCH)
constexpr char kBuildId[] = "Atlas OS 002 Crash bench";
#elif defined(ATLAS_PSRAM_PROBE)
constexpr char kBuildId[] = "Atlas OS 002 PSRAM probe";
#elif defined(ATLAS_METRICS_PERIODIC)
constexpr char kBuildId[] = "Atlas OS 002 Metrics checkpoint 1";
#elif defined(ATLAS_LITTLEFS_PRODUCTION)
constexpr char kBuildId[] = "Atlas OS 002 LittleFS production storage";
#else
constexpr char kBuildId[] = "Atlas OS 002 checkpoint 20 (legacy storage)";
#endif
#ifdef ATLAS_DIAGNOSTICS_DEBUG
diagnostics::Log logEvents{diagnostics::Level::debug};
#else
diagnostics::Log logEvents;
#endif
messages::History smsHistory;
#ifdef ATLAS_SMS_BENCH
constexpr char kHistoryKey[] = "sms_bench";
messages::SmsService smsService(smsHistory, kHistoryKey, cellular_board::smsTransport());
bool smsEnabled = false;
bool smsRequested = false;
char smsPeer[messages::addressCapacity]{};
// The armed peer and inbox window survive restarts so a sleep cycle or a
// USB drop cannot silently disable the wake reconciliation.
constexpr char kArmedKey[] = "sms_bench_armed";
uint64_t smsInboxSince = 0;
bool smsScanRequested = false;

struct ArmedRecord {
  char peer[messages::addressCapacity];
  uint64_t inboxSince;
};

void saveSmsArmed() {
  ArmedRecord record{};
  std::strcpy(record.peer, smsPeer);
  record.inboxSince = smsInboxSince;
  storage::write(kArmedKey, &record, sizeof(record));
}

void loadSmsArmed() {
  ArmedRecord record{};
  size_t size = sizeof(record);
  if (storage::read(kArmedKey, &record, size) != storage::ReadResult::ok ||
      size != sizeof(record) || record.peer[0] == '\0') {
    return;
  }
  if (!smsService.setPeer(record.peer)) return;
  std::strcpy(smsPeer, record.peer);
  smsEnabled = true;
  smsInboxSince = record.inboxSince;
  Serial.println("sms bench peer restored from storage");
}
#else
#if defined(ATLAS_LITTLEFS_PRODUCTION)
records::LittleFsFiles smsFiles("/atlasdata");
records::MessageStore smsStore(smsFiles);
records::CallStore callStore(smsFiles);
cellular::CallStateService calls;
records::Tombstones smsTombstones(smsFiles);
records::LittleFsSmsRecords smsRecords(smsStore, &smsTombstones);
messages::SmsService smsService(smsRecords, cellular_board::smsTransport(), true, true);
bool smsStorageReady = false;
uint32_t smsStoredCount = 0;
#else
constexpr auto kHistoryKey = messages::storageKey;
messages::SmsService smsService(smsHistory, kHistoryKey, cellular_board::smsTransport(), true);
#endif
#endif
shell::State state;
shell::InputDispatcher inputDispatcher;
#ifdef ATLAS_USB_GADGET
// Register both HID collections before Arduino starts the composite USB device.
gadget::EspHid gadgetOutput;
gadget::App<gadget::EspHid> gadgetApp(gadgetOutput);
#endif
unsigned long lastBatterySample = 0;

bool messagesEnabled() {
#ifdef ATLAS_SMS_BENCH
  return smsEnabled;
#elif defined(ATLAS_LITTLEFS_PRODUCTION)
  return apps::messagesAllowed(state, smsStorageReady);
#else
  return apps::messagesAllowed(state, true);
#endif
}

#if defined(ATLAS_LITTLEFS_PRODUCTION)
bool initializeSmsStorage() {
  if (!record_mount::mount()) return false;

  records::MigrationInfo migrationInfo;
  const auto migration = records::migrateLegacy(smsFiles, migrationInfo);
  if (migration.status != records::Status::ok) {
    atlasConsole().printf("sms storage unavailable: migration failed stage=%d status=%d\n",
                  static_cast<int>(migration.stage), static_cast<int>(migration.status));
    return false;
  }
  atlasConsole().printf("sms storage ready contacts=%u messages=%u migrated=%d\n",
                static_cast<unsigned>(migrationInfo.contactCount),
                static_cast<unsigned>(migrationInfo.messageCount),
                migration.alreadyCommitted ? 0 : 1);
  smsStorageReady = true;
  return true;
}

records::Status refreshSmsHistory(bool rebuild = true) {
  return apps::refreshHistory(state, smsStore, smsHistory, smsStoredCount, rebuild);
}
#endif

#ifdef ATLAS_SETTINGS_BENCH
constexpr char kContactKey[] = "demo_contacts";

radio::ToggleResult refuseWifiChange(bool) {
  return {false, radio_board::wifiState()};
}
#elif defined(ATLAS_CONTACTS_BENCH)
constexpr char kContactKey[] = "bench_contacts";
#else
constexpr const char* kContactKey = contacts::storageKey;
#endif

#if defined(ATLAS_SETTINGS_BENCH) || defined(ATLAS_CONTACTS_BENCH)
void seedDemoContacts() {
  state.demoContacts = true;
  auto& book = state.contactBook;
  const auto loaded = contacts::load(book, kContactKey);
  if (loaded == contacts::LoadResult::empty) {
    if (contacts::insert(book, "Ada Example", "+12025550101", kContactKey) !=
        contacts::ChangeResult::saved ||
        contacts::insert(book, "Lin Example", "+12025550102", kContactKey) !=
        contacts::ChangeResult::saved) {
      Serial.println("contacts demo seed failed");
    }
  }
}
#endif

const settings::Radio wifiControl{radio_board::setWifi, radio_board::wifiState};
const settings::Radio bluetoothControl{radio_board::setBluetooth, radio_board::bluetoothState};

#ifdef ATLAS_BENCH_FIXTURES
bool failModemProbe() {
  return false;
}

void showFixtureStatus() {
  auto& status = state.status;
  memcpy(status.time, "12:34", sizeof(status.time));
  status.cellular = shell::LinkState::disconnected;
  status.wifi = shell::LinkState::disconnected;
  status.bluetooth = shell::LinkState::off;
  status.battery = 72;
  status.charge = shell::ChargeState::charging;
  status.fixture = true;
}
#endif

#if defined(ATLAS_BENCH_FIXTURES) || defined(ATLAS_POWER_BENCH)
void verifyStorageFixture() {
  constexpr char kKey[] = "bench_fixture";
  constexpr uint8_t kFixture[] = {0xa7, 0x01, 0x15, 0x5a};
  uint8_t bytes[sizeof(kFixture)]{};
  size_t size = sizeof(bytes);
  switch (storage::read(kKey, bytes, size)) {
    case storage::ReadResult::missing:
      Serial.println("nvs fixture missing");
      Serial.println(storage::write(kKey, kFixture, sizeof(kFixture))
                         ? "nvs fixture saved" : "nvs fixture write failed");
      break;
    case storage::ReadResult::ok:
      Serial.println(size == sizeof(kFixture) && memcmp(bytes, kFixture, size) == 0
                         ? "nvs fixture retained and matched" : "nvs fixture differs");
      break;
    case storage::ReadResult::error:
      Serial.println("nvs fixture read failed");
      break;
  }
}
#endif

#ifdef ATLAS_POWER_BENCH
power::Battery detachedSample;
bool sawBatteryOnly = false;
unsigned keyboardWakes = 0;

void logBattery(const char* label, const power::Battery& battery) {
  Serial.printf("%s percent=%d millivolts=%d supply=%s charge=%s low=%d\n",
                label, battery.percent, battery.millivolts, power::supplyLabel(battery.supply),
                power::chargeLabel(battery.charge), power::isLow(battery));
}

bool simulateRadioFailure(bool) {
  return false;
}

void reportRadio(const char* name, bool enabled, radio::ToggleResult result) {
  Serial.printf("radio %s request=%s result=%s state=%s\n", name, enabled ? "On" : "Off",
                result.applied ? "ok" : "failed", radio::label(result.state));
}

void runBenchCommand(char command) {
  switch (command) {
    case 'w': reportRadio("wifi", true, radio_board::setWifi(true)); break;
    case 'W': reportRadio("wifi", false, radio_board::setWifi(false)); break;
    case 'b': reportRadio("bluetooth", true, radio_board::setBluetooth(true)); break;
    case 'B': reportRadio("bluetooth", false, radio_board::setBluetooth(false)); break;
    case 'x':
      reportRadio("wifi", true, radio::set(true, simulateRadioFailure, radio_board::wifiState));
      break;
    case 'y':
      reportRadio("bluetooth", true,
                  radio::set(true, simulateRadioFailure, radio_board::bluetoothState));
      break;
    case 'p':
      logBattery("battery current", state.battery);
      if (sawBatteryOnly) {
        logBattery("battery unplugged observation", detachedSample);
      }
      Serial.printf("power keyboard wake count=%u\n", keyboardWakes);
      break;
    default:
      break;
  }
}
#endif

bool refreshBattery() {
  const power::Battery previous = state.battery;
  state.battery = power_board::readBattery();
  lastBatterySample = millis();
  const bool changed = state.battery.percent != previous.percent ||
                       state.battery.supply != previous.supply || state.battery.charge != previous.charge ||
                       (state.page == shell::Page::statistics &&
                        (state.battery.millivolts + 50) / 100 != (previous.millivolts + 50) / 100);
#ifdef ATLAS_POWER_BENCH
  if (state.battery.supply == power::Supply::battery) {
    detachedSample = state.battery;
    sawBatteryOnly = true;
  }
  if (changed) {
    logBattery("battery", state.battery);
  }
#endif
  return changed;
}

uint64_t clockNowMs() {
  return esp_timer_get_time() / 1000;
}

#include "platform/runtime_diagnostics.inc"

uint32_t renderScreen(bool full, bool statusOnly = false) {
  if (terminalFrameId) return 0;
  shell::FrameRequest request;
  request.submittedUs = metricsTime();
  request.full = full;
  request.statusOnly = statusOnly;
  request.hasInput = frameInput;
  request.inputUs = firstFrameInputUs;
  frameInput = false;
  return shell::submitFrame(state, request);
}

power::Quiesce powerQuiesce;

#ifdef ATLAS_STANDBY_TRIAL
bool resleepAfterSms = false;
bool standbyFrameInterrupted = false;
uint64_t cellularWakeMs = 0;
uint32_t unreadAtSleep = 0;
unsigned receivedAtSleep = 0;
cellular::StandbyPollSchedule standbyPoll;

bool registeredSleepRequested() {
  return messagesEnabled() && (state.powerAction == shell::PowerAction::sleep ||
                               terminalAction == shell::PowerAction::sleep);
}
#endif

#include "platform/power_port.inc"

void executePowerAction() {
  powerQuiesce.reset();
  runtime::executePowerAction<PowerPort>(state);
}

#ifdef ATLAS_SMS_BENCH
bool showSmsBenchResult() {
  static bool ready = false;
  static messages::SendResult sent = messages::SendResult::idle;
  static messages::ChangeResult receiveResult = messages::ChangeResult::missing;
  static unsigned received = 0;
  static unsigned duplicates = 0;
  static int restoreResult = 0;
  static unsigned notifications = 0;
  static unsigned decoded = 0;
  static unsigned unmatched = 0;
  static unsigned inboxChecks = 0;
  if (inboxChecks != smsService.inboxChecks()) {
    inboxChecks = smsService.inboxChecks();
    Serial.printf("sms bench inbox checks=%u records=%u\n", inboxChecks, smsService.inboxRecords());
  }
  if (notifications != smsService.notifications() || decoded != smsService.decoded() ||
      unmatched != smsService.unmatched()) {
    notifications = smsService.notifications();
    decoded = smsService.decoded();
    unmatched = smsService.unmatched();
    Serial.printf("sms bench notices=%u decoded=%u unmatched=%u\n", notifications, decoded, unmatched);
  }
  if (restoreResult != smsService.restoreResult()) {
    restoreResult = smsService.restoreResult();
    Serial.printf("sms bench restore=%d\n", restoreResult);
    if (restoreResult == 2) {
      smsEnabled = false;
      smsInboxSince = 0;
      smsScanRequested = false;
      smsPeer[0] = '\0';
      storage::write(kArmedKey, smsPeer, 1);
    }
  }
  if (ready != smsService.ready()) {
    ready = smsService.ready();
    Serial.printf("sms bench ready=%d\n", ready);
  }
  if (sent == smsService.sendResult() && received == smsService.received() &&
      duplicates == smsService.duplicates() && receiveResult == smsService.receiveResult()) {
    return false;
  }
  sent = smsService.sendResult();
  received = smsService.received();
  duplicates = smsService.duplicates();
  receiveResult = smsService.receiveResult();
  if (state.historyResult != messages::LoadResult::error) {
    state.historyResult = smsHistory.count == 0 ? messages::LoadResult::empty
                                                : messages::LoadResult::ready;
  }
  Serial.printf("sms bench send=%d received=%u duplicates=%u receiveResult=%d history=%u\n",
                static_cast<int>(sent), received, duplicates, static_cast<int>(receiveResult),
                static_cast<unsigned>(smsHistory.count));
  return true;
}

void readSmsBench() {
  static char command[48]{};
  static size_t length = 0;
  static bool overflow = false;
  for (unsigned i = 0; i < sizeof(command) && Serial.available(); ++i) {
    const char value = static_cast<char>(Serial.read());
    if (value == '\n' || value == '\r') {
      command[length] = '\0';
      if (!overflow && std::strncmp(command, "peer ", 5) == 0 && !smsEnabled) {
        char* number = command + 5;
        char* national = std::strchr(number, ' ');
        if (national != nullptr) *national++ = '\0';
        if (state.historyResult != messages::LoadResult::error && smsService.setPeer(number, national)) {
          std::strcpy(smsPeer, number);
          smsEnabled = true;
          saveSmsArmed();
          Serial.println("sms bench peer armed");
        } else {
          Serial.println("sms bench command refused");
        }
      } else if (!overflow && std::strcmp(command, "send") == 0 && smsEnabled && !smsRequested) {
        smsRequested = smsService.requestSend(smsPeer, "Atlas OS Messages test");
        Serial.printf("sms bench request=%d\n", smsRequested);
      } else if (!overflow && std::strncmp(command, "scan ", 5) == 0 && smsEnabled) {
        char* end = nullptr;
        const uint64_t since = std::strtoull(command + 5, &end, 10);
        if (end != command + 5 && *end == '\0' && since > 1700000000) {
          smsInboxSince = since;
          smsScanRequested = true;
          smsService.checkInbox(since, millis());
          saveSmsArmed();
          Serial.println("sms bench inbox check requested");
        } else {
          Serial.println("sms bench command refused");
        }
      } else if (!overflow && std::strcmp(command, "off") == 0) {
        smsEnabled = false;
        smsInboxSince = 0;
        smsScanRequested = false;
        smsPeer[0] = '\0';
        storage::write(kArmedKey, &smsPeer, 1);
        smsService.restoreSettings();
        Serial.println("sms bench restoring settings");
      } else if (length != 0) {
        Serial.println("sms bench command refused");
      }
      length = 0;
      overflow = false;
    } else if (length < sizeof(command) - 1) {
      command[length++] = value;
    } else {
      overflow = true;
    }
  }
}

void seedSmsBench() {
  if (state.historyResult != messages::LoadResult::empty) return;
  messages::Message sample;
  std::strcpy(sample.address, "EXAMPLE");
  std::strcpy(sample.body, "A sample incoming message.");
  if (messages::append(smsHistory, sample, kHistoryKey) != messages::ChangeResult::saved) return;
  std::strcpy(sample.address, "TEST");
  std::strcpy(sample.body, "A sample outgoing message.");
  sample.unixSeconds = 1797256800;
  sample.direction = messages::Direction::outgoing;
  sample.status = messages::Status::sent;
  messages::append(smsHistory, sample, kHistoryKey);
  state.historyResult = messages::LoadResult::ready;
}
#endif

#if defined(ATLAS_LITTLEFS_PRODUCTION)
void observeCall(cellular::VoiceObservation observation, const char* number = nullptr) {
  apps::observeVoice(state, calls, observation, number,
      [] {
#ifdef ATLAS_STANDBY_TRIAL
        resleepAfterSms = false;
#endif
      },
      [](cellular::CallState value) { atlasConsole().printf("call state=%d\n", static_cast<int>(value)); },
      [](const cellular::CallRecord& record) {
        if (!smsStorageReady) return;
        uint32_t id = 0;
        const auto status = callStore.add(record, id);
        if (status != records::Status::ok) {
          atlasConsole().printf("call history write failed status=%d\n", static_cast<int>(status));
        }
      }, cellular_board::watchVoice);
}
#endif

bool updateCellular(uint32_t now) {
  static apps::RegistrationPolicy policy;
#ifdef ATLAS_STANDBY_TRIAL
  const bool keepRegistered = registeredSleepRequested();
#else
  constexpr bool keepRegistered = false;
#endif
#ifdef ATLAS_LITTLEFS_PRODUCTION
  constexpr bool voice = true;
#else
  constexpr bool voice = false;
#endif
  const auto intent = policy.evaluate(state, clockNowMs(), terminalFrameId != 0,
                                      messagesEnabled(), keepRegistered, voice);
  return apps::pollTelephony(state, intent, now,
      [](shell::State& screen, uint32_t tick) {
#if defined(ATLAS_LITTLEFS_PRODUCTION)
        return apps::applyPhone(screen,
            [tick](cellular::PhoneAction action, const char* number) {
              return cellular_board::voiceCommand(action, number, tick);
            },
            [](cellular::PhoneAction action, bool submitted) {
              atlasConsole().printf("call action=%d submitted=%d\n", static_cast<int>(action), submitted);
            }, observeCall, tick);
#else
        (void)screen;
        (void)tick;
        return cellular::PhoneAction::none;
#endif
      },
      [](apps::Registration request, uint32_t tick) {
        cellular_board::enableSms(request.sms);
        cellular_board::request(request.open);
#ifdef ATLAS_SMS_BENCH
        if (request.sms && smsInboxSince > 1700000000 && !smsScanRequested) {
          smsScanRequested = true;
          smsService.checkInbox(smsInboxSince, tick);
        }
#endif
        const auto start = metricsTime();
        if (request.open && timingModem) recordTiming(Timing::modemGap, lastModemPollUs, start);
        timingModem = request.open;
        lastModemPollUs = start;
        cellular_board::poll(tick);
        if (request.open) recordTiming(Timing::modemPoll, start, metricsTime());
        return voice && cellular_board::takeVoiceCommandError();
      }, cellular_board::snapshot,
      [](const cellular::Snapshot& cell, bool linkChanged) {
        if (linkChanged) recordEvent(diagnostics::Event::modemChanged, static_cast<int32_t>(cell.modem));
        atlasConsole().printf("cellular modem=%s sim=%s lte=%s csq=%d bars=%d\n",
                      cellular::label(cell.modem), cellular::label(cell.sim),
                      cellular::label(cell.network), cell.rssi, cellular::bars(cell));
      });
}

#ifndef ATLAS_SMS_BENCH
bool updateCompose() {
  return apps::updateCompose(state, smsService, messagesEnabled, []() {
#if defined(ATLAS_LITTLEFS_PRODUCTION)
    return smsStoredCount >= records::MessageStore::limit;
#else
    return smsHistory.count == messages::maxEntries;
#endif
  });
}
#endif

void loadLocalAppOnEntry(shell::Page previousPage) {
  apps::onEntry(state, previousPage,
#ifdef ATLAS_LITTLEFS_PRODUCTION
      smsStorageReady, [] { refreshSmsHistory(false); },
#else
      false, [] {},
#endif
      [] {
    const auto readStartUs = metricsTime();
    state.contactsResult = contacts::load(state.contactBook, kContactKey);
    recordTiming(Timing::storageRead, readStartUs, metricsTime());
      }, [] {
    multi_heap_info_t heap{};
    heap_caps_get_info(&heap, kInternalHeap);
    multi_heap_info_t psram{};
    heap_caps_get_info(&psram, kExternalHeap);
    auto& statistics = state.statistics;
    statistics.heapFreeBytes = heap.total_free_bytes;
    statistics.heapTotalBytes = heap.total_free_bytes + heap.total_allocated_bytes;
    statistics.psramFreeBytes = psram.total_free_bytes;
    statistics.psramTotalBytes = psram.total_free_bytes + psram.total_allocated_bytes;
    const auto readStartUs = metricsTime();
    statistics.nvs = storage::capacity();
    recordTiming(Timing::storageRead, readStartUs, metricsTime());
    if (kStructuredLogging) reportLine = 0;
    atlasConsole().printf("statistics heap_free_bytes=%zu heap_total_bytes=%zu "
                  "nvs_free_entries=%zu nvs_total_entries=%zu\n",
                  statistics.heapFreeBytes, statistics.heapTotalBytes,
                  statistics.nvs.freeEntries, statistics.nvs.totalEntries);
      });
}

void describeSettings() {
  const auto& prefs = state.preferences;
  atlasConsole().printf("settings wifi=%s bluetooth=%s saved_wifi=%d saved_bt=%d saver=%d interval_ms=%lu error=%s\n",
                radio::label(prefs.wifi), radio::label(prefs.bluetooth), prefs.saved.wifi,
                prefs.saved.bluetooth, prefs.saved.batterySaver,
                power::batteryPollInterval(prefs.saved.batterySaver),
                settings::errorMessage(prefs.error));
}

void describeScreen() {
  const auto status = shell::formatStatus(state.status);
  static bool firstScreen = true;
  static shell::Page lastPage = shell::Page::home;
  static size_t lastSelection = 0;
  if (firstScreen || state.page != lastPage || state.selection != lastSelection) {
    recordEvent(diagnostics::Event::routeChanged, static_cast<int32_t>(state.page));
    firstScreen = false;
    lastPage = state.page;
    lastSelection = state.selection;
  }
  if (kStructuredLogging) {
    atlasConsole().printf("shell page=%s selected=%s focus=%d\n",
                  shell::pageName(state), shell::appName(state.selection), state.focused);
  } else {
    atlasConsole().printf("shell page=%s selected=%s focus=%d text_length=%u\n",
                  shell::pageName(state), shell::appName(state.selection),
                  state.focused, static_cast<unsigned>(state.length));
  }
  atlasConsole().printf("status %s | %s\n", status.first, status.second);
  if (state.page == shell::Page::app && state.selection == shell::settingsApp) {
    describeSettings();
  }
  if (state.page == shell::Page::statistics) {
    const auto lines = shell::formatStatistics(state.statistics);
    atlasConsole().printf("statistics display heap=%s | nvs=%s\n", lines.heap, lines.nvs);
    atlasConsole().printf("statistics device supply=%s wifi=%s bluetooth=%s modem=%s lte=%s signal=%d touch=%d keyboard=%d motion=unavailable\n",
                  power::supplyLabel(state.battery.supply), radio::label(state.preferences.wifi),
                  radio::label(state.preferences.bluetooth), cellular::label(state.cellular.modem),
                  cellular::label(state.cellular.network), state.status.signal,
                  state.touchAvailable, state.keyboardAvailable);
  }
  if (state.selection == shell::contactsApp &&
      (state.page == shell::Page::app || state.page == shell::Page::contactDetail ||
       state.page == shell::Page::contactForm || state.page == shell::Page::contactDelete)) {
    atlasConsole().printf("contacts result=%d count=%u demo=%d\n", static_cast<int>(state.contactsResult),
                  static_cast<unsigned>(state.contactBook.count), state.demoContacts);
  }
  if (state.selection == shell::messagesApp &&
      (state.page == shell::Page::app || state.page == shell::Page::conversation ||
       state.page == shell::Page::messageDetail)) {
    atlasConsole().printf("messages status=%d count=%u demo=%d\n",
                  static_cast<int>(state.historyResult), static_cast<unsigned>(state.messageTotal),
                  state.demoMessages);
  }
  if (state.page == shell::Page::touchTest && state.touchSeen) {
    atlasConsole().printf("diagnostics touch %s x=%d y=%d\n", state.touchDown ? "down" : "up",
                  state.touchX, state.touchY);
  }
  if (!kStructuredLogging && state.page == shell::Page::keyboardTest && state.keyCode != 0) {
    atlasConsole().printf("diagnostics key %s code=%u value=%u\n", state.keyDown ? "down" : "up",
                  static_cast<unsigned>(state.keyCode),
                  static_cast<unsigned>(static_cast<uint8_t>(state.keyValue)));
  }
}

#ifdef ATLAS_USB_GADGET
void reportInputHealth() {
  // Boot totals only. Never log key codes, text or subscriber identifiers.
  atlasConsole().printf("device reset=%d wakes=%u key_events=%lu cellular=%d sms=%d registered=%d\n",
                       resetReasonCode, wakeCount,
                       static_cast<unsigned long>(timings[static_cast<size_t>(Timing::keyRead)].count),
                       state.preferences.cellularEnabled, messagesEnabled(),
                       cellular::registered(state.cellular.network));
}
#endif

void serviceKeyboard() {
  const auto health = keyboard::maintain(millis());
  const bool ready = health != keyboard::Health::unavailable;
  if (state.keyboardAvailable == ready && health != keyboard::Health::recovered) return;
  state.keyboardAvailable = ready;
  state.keyDown = false;
#ifdef ATLAS_USB_GADGET
  gadgetApp.device().stop();
#endif
  atlasConsole().println(ready ? "keypad recovered" : "keypad lost");
  if (state.page == shell::Page::keyboardTest || state.page == shell::Page::statistics ||
      shell::gadgetOpen(state)) renderScreen(true);
}

void pollRenderer() {
  shell::FrameCompletion frame{};
  const bool received = shell::takeFrameCompletion(frame);
  if (received) {
    shell::acknowledgeCallControls(state, frame.request, frame.result);
    if (frame.result == shell::FrameResult::complete) state.displayed = frame.request.displayed;
    recordFrameCompletion(frame);
    // One full retry per control layout. A failed return frame would otherwise
    // leave the foreground app touch-locked until another body update.
    static uint32_t retriedEpoch = 0;
    const auto epoch = state.phone.controlsEpoch();
    if (frame.result != shell::FrameResult::complete && !frame.request.statusOnly &&
        frame.request.terminal == shell::PowerAction::none && frame.request.callEpoch == epoch &&
        state.phone.displayedEpoch() != epoch && retriedEpoch != epoch) {
      retriedEpoch = epoch;
      renderScreen(true);
    }
  }
  if (!runtime::completeTerminal<PowerPort>(
          state, {terminalFrameId, terminalSubmittedUs, terminalAction}, received, frame)) return;
  shell::updateStatus(state, clockNowMs());
  renderScreen(true);
  describeScreen();
}
}

#include "os/runtime.h"
#include "platform/runtime_binding.h"

#ifdef ATLAS_MAPS_DEVICE
namespace internet_board { void bind(shell::State&, records::Files&); }
#endif
void setup() {
#if defined(ATLAS_MAPS_DEVICE) && defined(ARDUINO_ARCH_ESP32)
  internet_board::bind(state, smsFiles);
#endif
  runtime::start<NativeRuntimeBinding>();
}

void loop() {
#ifdef ATLAS_USB_GADGET
  if (atlasConsole().pump()) {
    atlasConsole().printf("gadget boot_ms=%llu home_us=%llu keyboard=%d touch=%d active=%d\n",
                         static_cast<unsigned long long>(clockNowMs()),
                         static_cast<unsigned long long>(bootHomeUs), state.keyboardAvailable,
                         state.touchAvailable, state.gadget.active);
    reportInputHealth();
    describeScreen();
  }
#endif
  serviceKeyboard();
  runtime::tick<NativeRuntimeBinding>();
}
