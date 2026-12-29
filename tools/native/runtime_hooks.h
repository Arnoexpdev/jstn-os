#pragma once
// Private SDK-free hooks. The entry body under test is extracted verbatim.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#ifdef ATLAS_HEADLESS
#include "platforms/linux/blob_store.h"
#include "records/sms_records.h"
#include "apps/history.h"
#include "apps/entry.h"
#include "apps/compose.h"
#include "apps/phone.h"
#include "unavailable_devices.h"
#include "diagnostics/provider.h"
#include "shell/render_queue.h"
#include <sstream>
#else
#include "headless/fixture_storage.h"
#endif
#include "shell/shell.h"
#include "shell/input_dispatch.h"
#include "power/quiesce.h"
#include "diagnostics/log.h"
#include "records/file.h"

static std::vector<std::string> trace;
static void mark(const char* s) { trace.emplace_back(s); }
static uint64_t now64 = 1000;
static uint32_t now32 = 1000, us = 100;
static bool inputAvailable = true, rendererAvailable = true, storageReady = true;
static bool modemStopped = true, supplyBattery = true, activeCall = false;
static bool cellularChanged = false, composeChanged = false, framePending = false;
static bool notifySms = false, finishFrame = false;
static unsigned smsReceived = 0;
static unsigned keyCount = 0, keyIndex = 0;
static bool touchPending = false;
static uint64_t clockNowMs() { return now64; }
static uint32_t millis() { return now32; }
static void delay(unsigned ms) { trace.push_back("delay:" + std::to_string(ms)); }
static uint32_t metricsTime() { return us++; }
enum class Timing { keyRead, touchRead, storageWrite };
static void recordTiming(Timing t, uint32_t, uint32_t) { trace.push_back("timing:" + std::to_string(int(t))); }
static void recordEvent(diagnostics::Event e, int32_t = 0) { trace.push_back("event:" + std::to_string(int(e))); }
static bool writeLog(const char*, size_t) { return true; }
struct SerialHook {
 bool pump() { return false; }
 void setTxTimeoutMs(unsigned) { mark("serial-timeout"); }
 void begin(unsigned) { mark("serial-begin"); }
 void println(const char* s) { trace.push_back(std::string("println:") + s); }
 template<class... T> void printf(const char* f, T... args) {
   char b[512]; std::snprintf(b, sizeof(b), f, args...); trace.push_back(std::string("printf:") + b);
 }
 int available() { mark("serial-available"); return 0; }
 int read() { return 0; }
} Serial;
static SerialHook& atlasConsole() { return Serial; }
struct LogHook { void drain(uint64_t, bool (*)(const char*, size_t)) { mark("log-drain"); } } logEvents;
#if defined(ATLAS_BENCH_FIXTURES) || defined(ATLAS_POWER_BENCH) || defined(ATLAS_SETTINGS_BENCH) || defined(ATLAS_CONTACTS_BENCH) || defined(ATLAS_SMS_BENCH)
constexpr bool kStructuredLogging = false;
#else
constexpr bool kStructuredLogging = true;
#endif
static constexpr char kBuildId[] = "fixture-build-id";
static constexpr const char* kHistoryKey = "fixture-history";
static constexpr const char* kContactKey = contacts::storageKey;
static constexpr uint32_t kSleepingModemStopped = 1, kSleepingModemOn = 2;
static uint32_t sleepInProgress = 0, appBytes = 0, appSlotBytes = 0;
static int resetReasonCode = 0, wakeCauseCode = 0, reportLine = 9;
static char sleepSummary[160]{};
static bool bootFrameResolved = false, frameInput = false;
static uint32_t terminalFrameId = 0;
static shell::PowerAction terminalAction = shell::PowerAction::none;
static bool resleepAfterSms = false, standbyFrameInterrupted = false;
static uint64_t cellularWakeMs = 0;
static unsigned unreadAtSleep = 0;
static shell::State state;
static shell::InputDispatcher inputDispatcher;
static messages::History smsHistory;
static bool smsStorageReady = true;
static uint32_t lastBatterySample = 1000;
static power::Quiesce powerQuiesce;
#ifdef ATLAS_HEADLESS
using offline::radioSet;
using offline::radioState;
#else
static radio::ToggleResult radioSet(bool) { return {true, radio::State::off}; }
static radio::State radioState() { return radio::State::off; }
#endif
static const settings::Radio wifiControl{radioSet, radioState}, bluetoothControl{radioSet, radioState};
static radio::ToggleResult refuseWifiChange(bool) { mark("refuse-wifi"); return {false, radio::State::off}; }
namespace radio_board { static radio::State wifiState() { return radio::State::off; } }
namespace board_bus { static int& i2c() { static int bus; return bus; } }
namespace board { static void initializeI2c(int&) { mark("i2c"); } }
static int esp_reset_reason() { mark("reset-reason"); return 1; }
static uint32_t esp_random() {
  static std::random_device source;
  return source();
}
static int esp_sleep_get_wakeup_cause() { mark("wake-cause"); return 4; }
struct EspHook { unsigned getSketchSize() { mark("app-size"); return 941488; } } ESP;
struct Partition { uint32_t size = 0x640000; };
static const Partition* esp_ota_get_running_partition() { static Partition p; mark("app-partition"); return &p; }
static void serviceKeyboard() {}  // Real board health checks run in keyboard_adapter.
namespace keyboard {
 struct Event { uint8_t code; char value; bool pressed; };
 static bool setup() { mark("keyboard-setup"); return inputAvailable; }
 static bool read(Event& e) {
   mark("key-read"); if (keyIndex == keyCount) return false;
   e = {uint8_t(++keyIndex), 'a', true}; return true;
 }
}
namespace touch {
 struct Point { int16_t x, y; };
 static bool setup() { mark("touch-setup"); return inputAvailable; }
 static bool read(Point& p, bool& down) { mark("touch-read"); p = {20,110}; down = true; bool result = touchPending; touchPending = false; return result; }
}
#ifdef ATLAS_HEADLESS
namespace power_board { static power::Battery readBattery() { return offline::battery(); } }
#else
namespace power_board { static power::Battery readBattery() { power::Battery b; b.supply = supplyBattery ? power::Supply::battery : power::Supply::external; return b; } }
#endif
struct SmsHook {
 bool active() const { return false; }
 unsigned received() { return smsReceived; } unsigned notifications() { return 0; }
 unsigned inboxChecks() { return 0; } unsigned inboxRecords() { return 0; }
 unsigned decoded() { return 0; } unsigned duplicates() { return 0; }
#ifdef ATLAS_HEADLESS
 messages::SendResult sendResult() { return messages::SendResult::idle; }
#else
 messages::ChangeResult sendResult() { return messages::ChangeResult::saved; }
#endif
#ifdef ATLAS_HEADLESS
 messages::ChangeResult receiveResult() { return messages::ChangeResult::saved; }
#else
 messages::ChangeResult result = messages::ChangeResult::saved;
 messages::ChangeResult receiveResult() { return result; }
#endif
} smsService;
struct CallHook { bool observeRestart() { mark("call-restart"); return true; } } calls;
#ifdef ATLAS_HEADLESS
static records::MessageStore* store;
static records::LittleFsSmsRecords* recordsAdapter;
static uint32_t storedCount;
static shell::RenderQueue frames;
static shell::FrameSnapshot activeFrame;
static bool failFrame;
static unsigned completedFrames, failedFrames;
struct RecordHook {
  messages::ChangeResult markRead(uint32_t id) { return recordsAdapter->markRead(id); }
  messages::ChangeResult removeIncoming(uint32_t id) { return recordsAdapter->removeIncoming(id); }
  messages::ChangeResult removeRecord(uint32_t id) { return recordsAdapter->removeRecord(id); }
} smsRecords;
#else
struct RecordHook {
 messages::ChangeResult markRead(uint32_t) { mark("message-read"); return messages::ChangeResult::saved; }
 messages::ChangeResult removeIncoming(uint32_t) { mark("message-remove-incoming"); return messages::ChangeResult::saved; }
 messages::ChangeResult removeRecord(uint32_t) { mark("message-remove"); return messages::ChangeResult::saved; }
} smsRecords;
#endif
#include "cellular/bench_observation.h"
static void observeCall(cellular::VoiceObservation) { mark("voice-observation"); }
namespace cellular_board {
 static void setup() { mark("cellular-setup"); }
 static void attachSms(SmsHook&) { mark("attach-sms"); }
 template<class F> void attachNetworkTime(F) { mark("attach-time"); }
 template<class F, class G> void attachVoice(F, G) {
#ifdef ATLAS_HEADLESS
   // Override the embedded production default before the first frame.
   offline::bindTelephony(state);
#else
   mark("attach-voice");
#endif
 }
 static bool stopped() { mark("modem-stopped"); return modemStopped; }
 static bool standbyReady() { mark("standby-ready"); return modemStopped; }
}
namespace diagnostics { static void reportPsramProbe(bool (*)(const char*, size_t)) { mark("psram-probe"); } }
namespace shell { bool startRenderer() { mark("renderer-start"); return rendererAvailable; } }
static bool initializeSmsStorage() { mark("storage-init"); smsStorageReady = storageReady; return storageReady; }
#ifdef ATLAS_HEADLESS
static records::Status refreshSmsHistory(bool rebuild = true) {
  // Private desktop storage starts without an SMS collection. Production
  // uses the migration gate and must still reject a missing generation.
  const bool fresh = state.historyResult == messages::LoadResult::empty && !storedCount;
  const auto result = apps::refreshHistory(state, *store, smsHistory, storedCount, rebuild);
  if (fresh && result == records::Status::missing) {
    state.historyResult = messages::LoadResult::empty;
    return records::Status::ok;
  }
  return result;
}
#else
static records::Status refreshSmsHistory(bool = false) { mark("history-refresh"); return storageReady ? records::Status::ok : records::Status::io; }
#endif
static bool failModemProbe() { return false; }
static void recoverCrashEvidence() { mark("recover-crash"); }
static void reportSleepSummary() { mark("sleep-report"); }
static void reportCrashEvidence() { mark("crash-report"); }
static void pollCrashFixture() { mark("crash-fixture"); }
static void reportMetrics() { mark("metrics-report"); }
static void showFixtureStatus() { mark("fixture-status"); }
static void verifyStorageFixture() { mark("storage-fixture"); }
static void seedSmsBench() { mark("sms-seed"); }
static void loadSmsArmed() { mark("sms-arm"); }
static void seedDemoContacts() { mark("contacts-seed"); }
static void describeSettings() { mark("settings-description"); }
static bool refreshBattery() {
  mark("battery-refresh");
  state.battery = power_board::readBattery();
#ifdef ATLAS_HEADLESS
  return false;
#else
  return true;
#endif
}
#ifdef ATLAS_HEADLESS
static void renderScreen(bool full, bool statusOnly = false) {
  shell::FrameRequest request;
  request.full = full;
  request.statusOnly = statusOnly;
  frames.submit(state, request);
}
#else
static void renderScreen(bool full, bool statusOnly = false) { trace.push_back(std::string("render:") + (full ? "full" : "partial") + (statusOnly ? ":status" : "")); framePending = true; }
#endif
static void describeScreen() { mark("screen-description"); }
static void runBenchCommand(char) { mark("bench-command"); }
static void readSmsBench() { mark("sms-read"); }
static bool showSmsBenchResult() { mark("sms-result"); return false; }
static void noteFrameInput(bool changed, uint32_t) { mark("frame-input"); frameInput = frameInput || changed; }
#ifdef ATLAS_HEADLESS
static void loadLocalAppOnEntry(shell::Page previous) {
  apps::onEntry(state, previous, smsStorageReady, [] { refreshSmsHistory(false); },
      [] { state.contactsResult = contacts::load(state.contactBook, kContactKey); },
      [] { state.statistics = {}; });
}
static void pollRenderer() {
  if (!frames.take(activeFrame)) return;
  if (failFrame) ++failedFrames;
  else {
    ++completedFrames;
    shell::acknowledgeCallControls(state, activeFrame.request, shell::FrameResult::complete);
    if (!activeFrame.request.statusOnly && activeFrame.request.terminal == shell::PowerAction::none)
      state.displayed = shell::displayedMessages(activeFrame.state);
  }
  failFrame = false;
}
static bool messagesEnabled() { return false; }
static bool updateCellular(unsigned long now) { return offline::poll(state, now); }
static bool updateCompose() {
  apps::OfflineSms service;
  return apps::updateCompose(state, service, messagesEnabled,
      [] { return storedCount >= records::MessageStore::limit; });
}
static void executePowerAction() {
  powerQuiesce.reset();
  offline::refusePower(state);
}

#else
static void loadLocalAppOnEntry(shell::Page) { mark("app-entry"); }
static void pollRenderer() { mark("renderer-poll"); if (finishFrame) { mark("frame-complete"); terminalFrameId = 0; } }
static bool messagesEnabled() { return true; }
static bool updateCellular(unsigned long) { mark("cellular-update"); if (notifySms) ++smsReceived; return cellularChanged; }
static bool updateCompose() { mark("compose-update"); return composeChanged; }
static bool registeredSleepRequested() { mark("registered-sleep"); return false; }
static void executePowerAction() { mark("power-execute"); state.powerAction = shell::PowerAction::none; }

#endif
#ifdef ATLAS_USB_GADGET
#include "apps/gadget_app.h"
struct GadgetSink {
  std::vector<gadget::KeyboardReport> keys;
  std::vector<gadget::MouseReport> mouse;
  bool connected = false;
  uint32_t epoch = 0;
  void begin() {}
  void poll(gadget::Controller<GadgetSink>& device, uint64_t now) {
    device.poll(connected, epoch, now);
  }
  bool send(gadget::KeyboardReport r) { keys.push_back(r); return true; }
  bool send(gadget::MouseReport r) { mouse.push_back(r); return true; }
};
static uint64_t bootHomeUs = 0;
static void reportInputHealth() {}
static GadgetSink gadgetOutput;
static gadget::App<GadgetSink> gadgetApp(gadgetOutput);
#endif
#include "os/runtime.h"
#include "platform/runtime_binding.h"
