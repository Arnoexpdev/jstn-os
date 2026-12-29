#pragma once
// Native-only composition. Included after the existing singleton helpers in main.cpp.
#include <utility>
struct NativeRuntimeBinding {
  using KeyEvent = keyboard::Event;
  static uint32_t randomWord() { return ::esp_random(); }
#ifdef ATLAS_USB_GADGET
  static auto gadgetApp() -> decltype((::gadgetApp)) { return ::gadgetApp; }
  static auto gadgetOutput() -> decltype((::gadgetOutput)) { return ::gadgetOutput; }
#endif
  using TouchPoint = touch::Point;
  using Timing = ::Timing;
  static auto sleepInProgress() -> decltype((::sleepInProgress)) { return ::sleepInProgress; }
  static auto kStructuredLogging() -> decltype((::kStructuredLogging)) { return ::kStructuredLogging; }
  static auto kBuildId() -> decltype((::kBuildId)) { return ::kBuildId; }
  static auto kSleepingModemStopped() -> decltype((::kSleepingModemStopped)) { return ::kSleepingModemStopped; }
  static auto kSleepingModemOn() -> decltype((::kSleepingModemOn)) { return ::kSleepingModemOn; }
  static auto sleepSummary() -> decltype((::sleepSummary)) { return ::sleepSummary; }
  static auto resetReasonCode() -> decltype((::resetReasonCode)) { return ::resetReasonCode; }
  static auto wakeCauseCode() -> decltype((::wakeCauseCode)) { return ::wakeCauseCode; }
  static auto state() -> decltype((::state)) { return ::state; }
  static auto smsHistory() -> decltype((::smsHistory)) { return ::smsHistory; }
#if !defined(ATLAS_LITTLEFS_PRODUCTION)
  static auto kHistoryKey() -> decltype((::kHistoryKey)) { return ::kHistoryKey; }
#endif
  static auto smsService() -> decltype((::smsService)) { return ::smsService; }
  static auto wifiControl() -> decltype((::wifiControl)) { return ::wifiControl; }
  static auto bluetoothControl() -> decltype((::bluetoothControl)) { return ::bluetoothControl; }
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  static auto smsStorageReady() -> decltype((::smsStorageReady)) { return ::smsStorageReady; }
#endif
  static auto bootFrameResolved() -> decltype((::bootFrameResolved)) { return ::bootFrameResolved; }
  static auto appBytes() -> decltype((::appBytes)) { return ::appBytes; }
  static auto appSlotBytes() -> decltype((::appSlotBytes)) { return ::appSlotBytes; }
#if defined(ATLAS_METRICS_PERIODIC)
  static auto reportLine() -> decltype((::reportLine)) { return ::reportLine; }
#endif
  static auto frameInput() -> decltype((::frameInput)) { return ::frameInput; }
  static auto terminalFrameId() -> decltype((::terminalFrameId)) { return ::terminalFrameId; }
  static auto terminalAction() -> decltype((::terminalAction)) { return ::terminalAction; }
#if defined(ATLAS_STANDBY_TRIAL)
  static auto resleepAfterSms() -> decltype((::resleepAfterSms)) { return ::resleepAfterSms; }
#endif
#if defined(ATLAS_STANDBY_TRIAL)
  static auto standbyFrameInterrupted() -> decltype((::standbyFrameInterrupted)) { return ::standbyFrameInterrupted; }
#endif
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  static auto smsRecords() -> decltype((::smsRecords)) { return ::smsRecords; }
#endif
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  static auto calls() -> decltype((::calls)) { return ::calls; }
#endif
  static auto inputDispatcher() -> decltype((::inputDispatcher)) { return ::inputDispatcher; }
  static auto logEvents() -> decltype((::logEvents)) { return ::logEvents; }
  static auto writeLog() -> decltype((::writeLog)) { return ::writeLog; }
  static auto kContactKey() -> decltype((::kContactKey)) { return ::kContactKey; }
  static auto powerQuiesce() -> decltype((::powerQuiesce)) { return ::powerQuiesce; }
  static auto lastBatterySample() -> decltype((::lastBatterySample)) { return ::lastBatterySample; }
#if defined(ATLAS_STANDBY_TRIAL)
  static auto cellularWakeMs() -> decltype((::cellularWakeMs)) { return ::cellularWakeMs; }
#endif
#if defined(ATLAS_STANDBY_TRIAL)
  static auto unreadAtSleep() -> decltype((::unreadAtSleep)) { return ::unreadAtSleep; }
#endif
  static auto serial() -> decltype(::atlasConsole()) { return ::atlasConsole(); }
  static auto esp() -> decltype((::ESP)) { return ::ESP; }
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  template<class... Args> static auto initializeSmsStorage(Args&&... args)
      -> decltype(::initializeSmsStorage(std::forward<Args>(args)...)) {
    return ::initializeSmsStorage(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto recordEvent(Args&&... args)
      -> decltype(::recordEvent(std::forward<Args>(args)...)) {
    return ::recordEvent(std::forward<Args>(args)...);
  }
  template<class... Args> static auto recoverCrashEvidence(Args&&... args)
      -> decltype(::recoverCrashEvidence(std::forward<Args>(args)...)) {
    return ::recoverCrashEvidence(std::forward<Args>(args)...);
  }
#if defined(ATLAS_BENCH_FIXTURES)
  template<class... Args> static auto failModemProbe(Args&&... args)
      -> decltype(::failModemProbe(std::forward<Args>(args)...)) {
    return ::failModemProbe(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_BENCH_FIXTURES)
  template<class... Args> static auto showFixtureStatus(Args&&... args)
      -> decltype(::showFixtureStatus(std::forward<Args>(args)...)) {
    return ::showFixtureStatus(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_BENCH_FIXTURES) || defined(ATLAS_POWER_BENCH)
  template<class... Args> static auto verifyStorageFixture(Args&&... args)
      -> decltype(::verifyStorageFixture(std::forward<Args>(args)...)) {
    return ::verifyStorageFixture(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  template<class... Args> static auto refreshSmsHistory(Args&&... args)
      -> decltype(::refreshSmsHistory(std::forward<Args>(args)...)) {
    return ::refreshSmsHistory(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto clockNowMs(Args&&... args)
      -> decltype(::clockNowMs(std::forward<Args>(args)...)) {
    return ::clockNowMs(std::forward<Args>(args)...);
  }
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  template<class... Args> static auto observeCall(Args&&... args)
      -> decltype(::observeCall(std::forward<Args>(args)...)) {
    return ::observeCall(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_SMS_BENCH)
  template<class... Args> static auto seedSmsBench(Args&&... args)
      -> decltype(::seedSmsBench(std::forward<Args>(args)...)) {
    return ::seedSmsBench(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_SMS_BENCH)
  template<class... Args> static auto loadSmsArmed(Args&&... args)
      -> decltype(::loadSmsArmed(std::forward<Args>(args)...)) {
    return ::loadSmsArmed(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto describeSettings(Args&&... args)
      -> decltype(::describeSettings(std::forward<Args>(args)...)) {
    return ::describeSettings(std::forward<Args>(args)...);
  }
#if defined(ATLAS_SETTINGS_BENCH) || defined(ATLAS_CONTACTS_BENCH)
  template<class... Args> static auto seedDemoContacts(Args&&... args)
      -> decltype(::seedDemoContacts(std::forward<Args>(args)...)) {
    return ::seedDemoContacts(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_SETTINGS_BENCH)
  static radio::ToggleResult refuseWifiChange(bool enabled) {
    return ::refuseWifiChange(enabled);
  }
#endif
  template<class... Args> static auto refreshBattery(Args&&... args)
      -> decltype(::refreshBattery(std::forward<Args>(args)...)) {
    return ::refreshBattery(std::forward<Args>(args)...);
  }
  template<class... Args> static auto renderScreen(Args&&... args)
      -> decltype(::renderScreen(std::forward<Args>(args)...)) {
    return ::renderScreen(std::forward<Args>(args)...);
  }
  template<class... Args> static auto describeScreen(Args&&... args)
      -> decltype(::describeScreen(std::forward<Args>(args)...)) {
    return ::describeScreen(std::forward<Args>(args)...);
  }
  template<class... Args> static auto reportSleepSummary(Args&&... args)
      -> decltype(::reportSleepSummary(std::forward<Args>(args)...)) {
    return ::reportSleepSummary(std::forward<Args>(args)...);
  }
  template<class... Args> static auto reportCrashEvidence(Args&&... args)
      -> decltype(::reportCrashEvidence(std::forward<Args>(args)...)) {
    return ::reportCrashEvidence(std::forward<Args>(args)...);
  }
#if defined(ATLAS_CRASH_BENCH)
  template<class... Args> static auto pollCrashFixture(Args&&... args)
      -> decltype(::pollCrashFixture(std::forward<Args>(args)...)) {
    return ::pollCrashFixture(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto reportMetrics(Args&&... args)
      -> decltype(::reportMetrics(std::forward<Args>(args)...)) {
    return ::reportMetrics(std::forward<Args>(args)...);
  }
#if defined(ATLAS_POWER_BENCH)
  template<class... Args> static auto runBenchCommand(Args&&... args)
      -> decltype(::runBenchCommand(std::forward<Args>(args)...)) {
    return ::runBenchCommand(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_SMS_BENCH)
  template<class... Args> static auto readSmsBench(Args&&... args)
      -> decltype(::readSmsBench(std::forward<Args>(args)...)) {
    return ::readSmsBench(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto metricsTime(Args&&... args)
      -> decltype(::metricsTime(std::forward<Args>(args)...)) {
    return ::metricsTime(std::forward<Args>(args)...);
  }
  template<class... Args> static auto recordTiming(Args&&... args)
      -> decltype(::recordTiming(std::forward<Args>(args)...)) {
    return ::recordTiming(std::forward<Args>(args)...);
  }
  template<class... Args> static auto noteFrameInput(Args&&... args)
      -> decltype(::noteFrameInput(std::forward<Args>(args)...)) {
    return ::noteFrameInput(std::forward<Args>(args)...);
  }
  template<class... Args> static auto loadLocalAppOnEntry(Args&&... args)
      -> decltype(::loadLocalAppOnEntry(std::forward<Args>(args)...)) {
    return ::loadLocalAppOnEntry(std::forward<Args>(args)...);
  }
  template<class... Args> static auto pollRenderer(Args&&... args)
      -> decltype(::pollRenderer(std::forward<Args>(args)...)) {
    return ::pollRenderer(std::forward<Args>(args)...);
  }
  template<class... Args> static auto messagesEnabled(Args&&... args)
      -> decltype(::messagesEnabled(std::forward<Args>(args)...)) {
    return ::messagesEnabled(std::forward<Args>(args)...);
  }
  template<class... Args> static auto executePowerAction(Args&&... args)
      -> decltype(::executePowerAction(std::forward<Args>(args)...)) {
    return ::executePowerAction(std::forward<Args>(args)...);
  }
  template<class... Args> static auto updateCellular(Args&&... args)
      -> decltype(::updateCellular(std::forward<Args>(args)...)) {
    return ::updateCellular(std::forward<Args>(args)...);
  }
#if !defined(ATLAS_SMS_BENCH)
  template<class... Args> static auto updateCompose(Args&&... args)
      -> decltype(::updateCompose(std::forward<Args>(args)...)) {
    return ::updateCompose(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_SMS_BENCH)
  template<class... Args> static auto showSmsBenchResult(Args&&... args)
      -> decltype(::showSmsBenchResult(std::forward<Args>(args)...)) {
    return ::showSmsBenchResult(std::forward<Args>(args)...);
  }
#endif
#if defined(ATLAS_STANDBY_TRIAL)
  template<class... Args> static auto registeredSleepRequested(Args&&... args)
      -> decltype(::registeredSleepRequested(std::forward<Args>(args)...)) {
    return ::registeredSleepRequested(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto delay(Args&&... args)
      -> decltype(::delay(std::forward<Args>(args)...)) {
    return ::delay(std::forward<Args>(args)...);
  }
  template<class... Args> static auto millis(Args&&... args)
      -> decltype(::millis(std::forward<Args>(args)...)) {
    return ::millis(std::forward<Args>(args)...);
  }
  template<class... Args> static auto initializeI2c(Args&&... args)
      -> decltype(::board::initializeI2c(std::forward<Args>(args)...)) {
    return ::board::initializeI2c(std::forward<Args>(args)...);
  }
  template<class... Args> static auto i2c(Args&&... args)
      -> decltype(::board_bus::i2c(std::forward<Args>(args)...)) {
    return ::board_bus::i2c(std::forward<Args>(args)...);
  }
  template<class... Args> static auto cellularSetup(Args&&... args)
      -> decltype(::cellular_board::setup(std::forward<Args>(args)...)) {
    return ::cellular_board::setup(std::forward<Args>(args)...);
  }
  template<class... Args> static auto resetReason(Args&&... args)
      -> decltype(::esp_reset_reason(std::forward<Args>(args)...)) {
    return ::esp_reset_reason(std::forward<Args>(args)...);
  }
  template<class... Args> static auto wakeCause(Args&&... args)
      -> decltype(::esp_sleep_get_wakeup_cause(std::forward<Args>(args)...)) {
    return ::esp_sleep_get_wakeup_cause(std::forward<Args>(args)...);
  }
  template<class... Args> static auto attachSms(Args&&... args)
      -> decltype(::cellular_board::attachSms(std::forward<Args>(args)...)) {
    return ::cellular_board::attachSms(std::forward<Args>(args)...);
  }
  template<class... Args> static auto attachNetworkTime(Args&&... args)
      -> decltype(::cellular_board::attachNetworkTime(std::forward<Args>(args)...)) {
    return ::cellular_board::attachNetworkTime(std::forward<Args>(args)...);
  }
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  template<class... Args> static auto attachVoice(Args&&... args)
      -> decltype(::cellular_board::attachVoice(std::forward<Args>(args)...)) {
    return ::cellular_board::attachVoice(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto keyboardSetup(Args&&... args)
      -> decltype(::keyboard::setup(std::forward<Args>(args)...)) {
    return ::keyboard::setup(std::forward<Args>(args)...);
  }
  template<class... Args> static auto touchSetup(Args&&... args)
      -> decltype(::touch::setup(std::forward<Args>(args)...)) {
    return ::touch::setup(std::forward<Args>(args)...);
  }
  template<class... Args> static auto startRenderer(Args&&... args)
      -> decltype(::shell::startRenderer(std::forward<Args>(args)...)) {
    return ::shell::startRenderer(std::forward<Args>(args)...);
  }
  template<class... Args> static auto runningPartition(Args&&... args)
      -> decltype(::esp_ota_get_running_partition(std::forward<Args>(args)...)) {
    return ::esp_ota_get_running_partition(std::forward<Args>(args)...);
  }
  template<class... Args> static auto readKey(Args&&... args)
      -> decltype(::keyboard::read(std::forward<Args>(args)...)) {
    return ::keyboard::read(std::forward<Args>(args)...);
  }
  template<class... Args> static auto readTouch(Args&&... args)
      -> decltype(::touch::read(std::forward<Args>(args)...)) {
    return ::touch::read(std::forward<Args>(args)...);
  }
#if defined(ATLAS_PSRAM_PROBE)
  template<class... Args> static auto reportPsramProbe(Args&&... args)
      -> decltype(::diagnostics::reportPsramProbe(std::forward<Args>(args)...)) {
    return ::diagnostics::reportPsramProbe(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto readBattery(Args&&... args)
      -> decltype(::power_board::readBattery(std::forward<Args>(args)...)) {
    return ::power_board::readBattery(std::forward<Args>(args)...);
  }
  template<class... Args> static auto modemStopped(Args&&... args)
      -> decltype(::cellular_board::stopped(std::forward<Args>(args)...)) {
    return ::cellular_board::stopped(std::forward<Args>(args)...);
  }
#if defined(ATLAS_STANDBY_TRIAL)
  template<class... Args> static auto standbyReady(Args&&... args)
      -> decltype(::cellular_board::standbyReady(std::forward<Args>(args)...)) {
    return ::cellular_board::standbyReady(std::forward<Args>(args)...);
  }
#endif
  template<class... Args> static auto wifiState(Args&&... args)
      -> decltype(::radio_board::wifiState(std::forward<Args>(args)...)) {
    return ::radio_board::wifiState(std::forward<Args>(args)...);
  }
};
