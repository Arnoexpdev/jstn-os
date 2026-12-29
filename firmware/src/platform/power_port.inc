// Native operations for the portable terminal-frame coordinator.
struct PowerPort {
  static void refreshBattery() { ::refreshBattery(); }
  static bool turnOff() { return radio_board::turnOff(); }
  static void restoreRadios() {
    settings::restoreRadios(state.preferences, wifiControl, bluetoothControl);
  }
  static void observeRadios() {
    state.preferences.wifi = wifiControl.observe();
    state.preferences.bluetooth = bluetoothControl.observe();
  }
  static uint64_t clockNowMs() { return ::clockNowMs(); }
  static uint32_t faceRandom() { return esp_random(); }
  static uint32_t metricsTime() { return ::metricsTime(); }
  static void log(const char* message) { atlasConsole().println(message); }
  static bool modemStopped() { return cellular_board::stopped(); }
  static void clearTerminal() { terminalAction = shell::PowerAction::none; }
  static void cancel(uint32_t id) { shell::cancelPendingFrame(id); }
  static void aborted(uint32_t id) {
    atlasConsole().printf("display power aborted id=%lu\n", static_cast<unsigned long>(id));
  }
  static void displayFailed() {
    snprintf(sleepSummary, sizeof(sleepSummary), "power sleep deferred display=failed\n");
  }
  static void supplyChanged() {
    snprintf(sleepSummary, sizeof(sleepSummary), "power sleep deferred supply=%s\n",
             power::supplyLabel(state.battery.supply));
  }
  static uint32_t submit(shell::PowerAction action) {
    shell::FrameRequest request;
    request.full = true;
    request.terminal = action;
    request.submittedUs = metricsTime();
    request.inputUs = firstFrameInputUs;
    request.hasInput = frameInput;
    frameInput = false;
    terminalFrameId = shell::submitFrame(state, request);
    terminalSubmittedUs = request.submittedUs;
    terminalAction = action;
#ifdef ATLAS_STANDBY_TRIAL
    standbyFrameInterrupted = false;
    receivedAtSleep = smsService.received();
    unreadAtSleep = state.unreadCount;
#endif
    return terminalFrameId;
  }
  static uint64_t prepare() {
#ifdef ATLAS_SMS_BENCH
    if (smsEnabled) cellular_board::suspendForSleep();
#endif
    recordEvent(diagnostics::Event::sleepRequested);
    atlasConsole().println("power entering light sleep");
    delay(35);
    return clockNowMs();
  }
#ifdef ATLAS_STANDBY_TRIAL
  static bool messagesEnabled() { return ::messagesEnabled(); }
  static bool inputDuringFrame() { return standbyFrameInterrupted; }
  static void interrupted(bool modemStopped, bool callActive) {
    snprintf(sleepSummary, sizeof(sleepSummary),
             "power sleep deferred modem_stopped=%d input=%d call=%d\n",
             modemStopped, standbyFrameInterrupted, callActive);
  }
  static void startPolling() { standbyPoll.start(millis()); }
  static void checkCalls() { cellular_board::checkCallsAfterWake(); }
  static bool inboxAvailable() {
    return smsService.ready() && cellular::registered(cellular_board::snapshot().network);
  }
  static void checkInbox(uint32_t now) { smsService.checkInbox(1, now); }
  static bool busy() { return cellular_board::standbyBusy(); }
  static void poll(uint32_t now) { cellular_board::poll(now); }
  static bool callActive() { return state.phone.controlsCall(); }
  static unsigned received() { return smsService.received(); }
  static power::SleepActivity service() {
    return runtime::serviceStandby<PowerPort>(standbyPoll, millis(), receivedAtSleep);
  }
  static void reconcile() {
    cellular_board::checkCallsAfterWake();
    smsService.checkInbox(1, millis());
  }
  static void markCellularWake() { cellularWakeMs = clockNowMs(); }
  static void resleep(bool enabled) { resleepAfterSms = enabled; }
  static bool refreshHistory() { return refreshSmsHistory() == records::Status::ok; }
#endif
  static power::SleepResult sleep(bool modemStopped, power::StandbyService service,
                                  uint64_t sleepStarted) {
    sleepInProgress = modemStopped ? kSleepingModemStopped : kSleepingModemOn;
    const auto report = power_board::sleepUntilKey(service);
    sleepInProgress = 0;
    const auto result = report.result;
    wakeCauseCode = report.cause;
    snprintf(sleepSummary, sizeof(sleepSummary),
             "power sleep exit modem_stopped=%d result=%u call=%d status=%d cause=%d completed=%u rejected=%u elapsed_ms=%llu\n",
             modemStopped, static_cast<unsigned>(result), state.phone.controlsCall(), report.status, report.cause,
             report.completed, report.rejected,
             static_cast<unsigned long long>(clockNowMs() - sleepStarted));
    ++wakeCount;
    timingModem = false;
    recordEvent(diagnostics::Event::wakeResult, static_cast<int32_t>(result));
    return result;
  }
  static void keyboardWake() {
    atlasConsole().println("power woke by keyboard");
#ifdef ATLAS_POWER_BENCH
    ++keyboardWakes;
#endif
  }
  static power::ShutdownResult shutdown() {
    recordEvent(diagnostics::Event::shutdownRequested);
    atlasConsole().println("power requesting battery cutoff");
    return power_board::shutdown();
  }
};
