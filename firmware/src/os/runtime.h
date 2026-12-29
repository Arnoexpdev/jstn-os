#pragma once
// One cooperative OS instance per binding specialization, matching the native singleton.
// Hooks are static compile-time bindings: no vtable, copied state or SDK includes.
#include "../apps/settings_contacts.h"
#ifdef ATLAS_USB_GADGET
#include "../apps/gadget_runtime.h"
#endif
#include "../apps/notes_store.h"
#include "../maps/service.h"
#include "../online/service.h"
#include "../apps/message_actions.h"
#include "../apps/telephony.h"
#include <cstdio>
#include <cstring>
#include "../shell/shell.h"
#include "../shell/input_dispatch.h"
#include "../power/quiesce.h"
#include "../diagnostics/log.h"
#include "../cellular/bench_observation.h"
#include "os/hal/files.h"

// GCC/Clang otherwise retain out-of-line template and lambda thunks at -Os.
#if defined(__GNUC__) || defined(__clang__)
#define ATLAS_RUNTIME_INLINE __attribute__((always_inline))
#else
#define ATLAS_RUNTIME_INLINE
#endif

namespace runtime {
template<class Native>
ATLAS_RUNTIME_INLINE inline void start() {
  const uint32_t interruptedSleep = Native::sleepInProgress();
  Native::sleepInProgress() = 0;
  if (Native::kStructuredLogging()) Native::serial().setTxTimeoutMs(0);
  Native::serial().begin(115200);
  Native::serial().println(Native::kBuildId());
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  Native::initializeSmsStorage();
#endif
  Native::cellularSetup();
  Native::initializeI2c(Native::i2c());
  const auto resetReason = static_cast<int32_t>(Native::resetReason());
  Native::resetReasonCode() = resetReason;
  Native::wakeCauseCode() = Native::wakeCause();
  if (interruptedSleep == Native::kSleepingModemStopped() || interruptedSleep == Native::kSleepingModemOn()) {
    snprintf(Native::sleepSummary(), sizeof(Native::sleepSummary()),
             "power sleep interrupted modem_stopped=%d reset=%d cause=%d\n",
             interruptedSleep == Native::kSleepingModemStopped(), Native::resetReasonCode(), Native::wakeCauseCode());
  }
  Native::recordEvent(diagnostics::Event::boot, resetReason);
  Native::serial().printf("boot reason=%d\n", static_cast<int>(resetReason));
#ifndef ATLAS_DISABLE_CRASH_DIAGNOSTICS
  Native::recoverCrashEvidence();
#endif
#ifdef ATLAS_BENCH_FIXTURES
  shell::start(Native::state(), Native::failModemProbe);
  Native::serial().println("startup modem failed (fixture)");
  Native::showFixtureStatus();
#else
  shell::start(Native::state(), nullptr);
#ifdef ATLAS_LITTLEFS_PRODUCTION
  Native::state().voiceAvailable = true;
  // An incoming call can interrupt Home before Contacts has ever opened.
  Native::state().contactsResult = contacts::load(Native::state().contactBook, Native::kContactKey());
#endif
#endif
#if defined(ATLAS_BENCH_FIXTURES) || defined(ATLAS_POWER_BENCH)
  Native::verifyStorageFixture();
#endif
  Native::state().history = &Native::smsHistory();
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  if (!Native::smsStorageReady() || Native::refreshSmsHistory() != records::Status::ok) {
    Native::state().historyResult = messages::LoadResult::error;
  }
#else
  Native::state().historyResult = messages::load(Native::smsHistory(), Native::kHistoryKey());
#endif
  Native::attachSms(Native::smsService());
  Native::attachNetworkTime([](const cellular::ModemClock& reading) ATLAS_RUNTIME_INLINE {
    if (online::service()) online::service()->carrier(reading.year, reading.month, reading.day, reading.secondsOfDay);
    apps::observeNetworkTime(Native::state(), reading, [] { return Native::clockNowMs(); });
  });
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  Native::attachVoice(
      [](cellular::VoiceObservation observation) ATLAS_RUNTIME_INLINE { Native::observeCall(observation); },
      []() ATLAS_RUNTIME_INLINE {
        if (Native::calls().observeRestart() && Native::state().phone.controlsCall()) Native::state().phone.setFailed();
      });
#endif
#ifdef ATLAS_SMS_BENCH
  Native::state().demoMessages = true;
  Native::seedSmsBench();
  Native::loadSmsArmed();
#endif
  settings::start(Native::state().preferences, Native::wifiControl(), Native::bluetoothControl());
  if (online::service()) online::service()->start(Native::state().internet);
  Native::describeSettings();
#if defined(ATLAS_SETTINGS_BENCH) || defined(ATLAS_CONTACTS_BENCH)
  Native::seedDemoContacts();
#endif
#ifdef ATLAS_SETTINGS_BENCH
  const settings::Radio refusedWifi{Native::refuseWifiChange, Native::wifiState};
  settings::toggle(Native::state().preferences, settings::Item::wifi, refusedWifi, Native::bluetoothControl());
  Native::state().selection = shell::settingsApp;
  Native::state().page = shell::Page::app;
#endif
  Native::refreshBattery();
  shell::updateStatus(Native::state(), Native::clockNowMs());
  Native::state().keyboardAvailable = Native::keyboardSetup();
  Native::state().touchAvailable = Native::touchSetup();
  Native::serial().printf("keyboard %s\n", Native::state().keyboardAvailable ? "ready" : "unavailable");
  Native::serial().printf("touch %s\n", Native::state().touchAvailable ? "ready" : "unavailable");
#ifdef ATLAS_USB_GADGET
  Native::gadgetOutput().begin();
  Native::gadgetOutput().poll(Native::gadgetApp().device(), Native::clockNowMs());
  Native::state().gadget = Native::gadgetApp().view();
#endif
  if (Native::startRenderer()) {
    Native::renderScreen(true);
  } else {
    Native::bootFrameResolved() = true;
    Native::serial().println("display worker unavailable");
  }
  if (Native::kStructuredLogging()) {
    Native::appBytes() = Native::esp().getSketchSize();
    const auto* running = Native::runningPartition();
    if (running) Native::appSlotBytes() = running->size;
#ifdef ATLAS_METRICS_PERIODIC
    Native::reportLine() = 0;
#endif
  }
  Native::describeScreen();
}

template<class Native>
ATLAS_RUNTIME_INLINE inline void tick() {
  using Timing = typename Native::Timing;
  Native::reportSleepSummary();
#ifndef ATLAS_DISABLE_CRASH_DIAGNOSTICS
  Native::reportCrashEvidence();
#endif
#ifdef ATLAS_CRASH_BENCH
  Native::pollCrashFixture();
#endif
#ifdef ATLAS_PSRAM_PROBE
  Native::reportPsramProbe(Native::writeLog());
#endif
  // Drain snapshots from the preceding iteration before any UI early return.
  if (Native::kStructuredLogging()) Native::logEvents().drain(Native::clockNowMs(), Native::writeLog());
  Native::reportMetrics();
  const shell::Page previousPage = Native::state().page;
  const bool previousShade = Native::state().shade.open;
  const auto previousUnread = Native::state().unreadCount;
  Native::frameInput() = false;
  bool changed = false;
#ifdef ATLAS_POWER_BENCH
  if (Native::serial().available() > 0) {
    const auto command = static_cast<char>(Native::serial().read());
    if (!Native::terminalFrameId() || command == 'p') Native::runBenchCommand(command);
  }
#endif
#if !defined(ATLAS_LITTLEFS_PRODUCTION)
  const auto previousSmsCount = Native::smsHistory().count;
#endif
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  const auto previousSmsReceived = Native::smsService().received();
  const auto previousSmsSendResult = Native::smsService().sendResult();
  const auto previousSmsReceiveResult = Native::smsService().receiveResult();
#endif
#ifdef ATLAS_SMS_BENCH
  Native::readSmsBench();
#endif
  const uint64_t inputNowMs = Native::clockNowMs();
#ifdef ATLAS_USB_GADGET
  Native::gadgetOutput().poll(Native::gadgetApp().device(), inputNowMs);
  changed = gadget::sync(Native::state(), Native::gadgetApp()) || changed;
#endif
  typename Native::KeyEvent event;
  for (unsigned i = 0; i < 10; ++i) {
    const auto readStartUs = Native::metricsTime();
    if (!Native::readKey(event)) break;
    Native::recordTiming(Timing::keyRead, readStartUs, Native::metricsTime());
    Native::inputDispatcher().pushKey(inputNowMs, event.code, event.value, event.pressed, readStartUs,
                                      Native::state().phone.controlsEpoch());
  }

  typename Native::TouchPoint point{};
  bool touched = false;
  const auto touchStartUs = Native::metricsTime();
  if (Native::readTouch(point, touched)) {
    Native::recordTiming(Timing::touchRead, touchStartUs, Native::metricsTime());
    Native::inputDispatcher().pushTouch(inputNowMs, point.x, point.y, touched, touchStartUs,
                                        Native::state().phone.displayedEpoch());
  }

  Native::inputDispatcher().drain(
      inputNowMs, shell::InputDispatcher::maxDrainPerTick,
      [](const shell::InputEvent& ev, void* ctx) ATLAS_RUNTIME_INLINE -> shell::DrainControl {
#ifdef ATLAS_STANDBY_TRIAL
        if (ev.active) Native::resleepAfterSms() = false;
        // The dispatcher tracks physical edges even when the UI discards
        // releases while waiting for the modem. A move is not a new press.
        if (Native::terminalAction() == shell::PowerAction::sleep && ev.active &&
            (ev.type == shell::InputType::key || ev.firstTouch))
          Native::standbyFrameInterrupted() = true;
#endif
        if (Native::terminalFrameId()) return shell::DrainControl::next;
        // A queued touch can predate the screen now visible. Retain the finger
        // state so a move or a held press cannot turn into a fresh answer.
        auto& screen = Native::state();
        if (ev.callEpoch != screen.phone.controlsEpoch() ||
            (ev.type == shell::InputType::touch && ev.active && !ev.firstTouch &&
             (screen.phone.controlsCall() || screen.shade.open || screen.page == shell::Page::power ||
              screen.page == shell::Page::shutdownConfirm || screen.page == shell::Page::dice ||
              (screen.page == shell::Page::app && screen.selection == shell::extrasApp)))) {
          if (ev.type == shell::InputType::touch) {
            screen.touchDown = ev.active;
            screen.homePress.pending = false;
          }
          return shell::DrainControl::next;
        }
        if (Native::state().powerAction != shell::PowerAction::none) return shell::DrainControl::stop;
        auto* anyChanged = static_cast<bool*>(ctx);
        const auto before = screen.page;
        const bool hadShade = screen.shade.open;
        const auto previousFirst = screen.homeFirst;
        const auto oldScreen = screen.internet.screen;
        const auto oldList = screen.internet.firstNetwork();
        const bool oldSymbols = screen.internet.password.symbols;
#ifdef ATLAS_USB_GADGET
        if (gadget::foreground(screen)) {
          // Overflow or a preceding expired event invalidates the rest
          // of this batch, including surviving presses.
          const bool redraw = Native::inputDispatcher().consumeResync()
              ? gadget::sync(screen, Native::gadgetApp(), true)
              : gadget::dispatch(screen, Native::gadgetApp(), ev);
          if (redraw) Native::noteFrameInput(true, ev.readStartUs);
          *anyChanged = redraw || *anyChanged;
          return shell::DrainControl::next;
        }
#endif
        auto finishInput = [&] {
#ifdef ATLAS_USB_GADGET
          if (before != shell::Page::gadget && gadget::foreground(screen))
            Native::gadgetApp().foreground(true);
#endif
          // Resolve each roll once, then wait for the result to reach the panel.
          const bool rolled = screen.dice.pending;
          if (rolled) screen.dice.roll(Native::randomWord);
          // Rows and controls can change meaning while the old e-paper frame is visible.
          const bool changedPage = before != screen.page && (screen.selection == shell::extrasApp ||
              before == shell::Page::power || screen.page == shell::Page::power ||
              screen.page == shell::Page::shutdownConfirm);
          const bool wifiChanged = (oldScreen == online::Screen::wifi && oldList != screen.internet.firstNetwork()) ||
              (oldScreen == online::Screen::password && oldSymbols != screen.internet.password.symbols);
          if (wifiChanged || oldScreen != screen.internet.screen || previousFirst != screen.homeFirst || hadShade != screen.shade.open || rolled || changedPage)
            screen.phone.invalidateControls();
        };
        if (ev.type == shell::InputType::key) {
          if (before == shell::Page::keyboardTest) {
            Native::recordEvent(diagnostics::Event::keyboardActivity, ev.active);
          }
          const bool keyChanged = shell::keyboardEvent(Native::state(), ev.code, ev.value, ev.active);
          Native::noteFrameInput(keyChanged, ev.readStartUs);
          *anyChanged = keyChanged || *anyChanged;
          finishInput();
          Native::loadLocalAppOnEntry(before);
          if (screen.internet.waiting() || screen.settingsAction != settings::Item::none || screen.timeApply ||
              screen.map.action != maps::Action::none ||
              Native::state().notebook.pending != notes::Action::none ||
              Native::state().contactAction != shell::ContactAction::none ||
              Native::state().compose.sendRequested ||
              Native::state().deleteId) {
            return shell::DrainControl::stop;
          }
          return shell::DrainControl::next;
        }

        if ((before == shell::Page::home || oldScreen == online::Screen::wifi) && !hadShade && !screen.phone.controlsCall()) {
          // Don't turn a missing move or an orphan release into an app launch.
          if (Native::inputDispatcher().touchLost() || (ev.active && !ev.firstTouch && !screen.touchDown)) {
            screen.homePress.pending = false;
            screen.touchDown = ev.active;
            return shell::DrainControl::next;
          }
        }
        const bool touchChanged = shell::touchEvent(Native::state(), ev.x, ev.y, ev.active);
        Native::noteFrameInput(touchChanged, ev.readStartUs);
        *anyChanged = touchChanged || *anyChanged;
        finishInput();
        Native::loadLocalAppOnEntry(before);
        if (screen.internet.waiting() || screen.settingsAction != settings::Item::none || screen.timeApply ||
            screen.map.action != maps::Action::none ||
            Native::state().notebook.pending != notes::Action::none || Native::state().deleteId ||
            Native::state().compose.sendRequested) return shell::DrainControl::stop;
        return shell::DrainControl::next;
      },
      &changed);

  Native::pollRenderer();
  const uint8_t resync = Native::inputDispatcher().consumeResync();
#ifdef ATLAS_USB_GADGET
  if (resync) changed = gadget::sync(Native::state(), Native::gadgetApp(), true) || changed;
#endif
  if ((resync & shell::InputDispatcher::resyncKey) != 0 && Native::state().keyDown) {
    Native::state().keyDown = false;
    changed = (Native::state().page == shell::Page::keyboardTest) || changed;
  }
  if ((resync & shell::InputDispatcher::resyncTouch) != 0 && Native::state().touchDown) {
    Native::state().touchDown = false;
    Native::state().homePress.pending = false;
    changed = (Native::state().page == shell::Page::touchTest) || changed;
  }

  if (Native::state().notebook.pending != notes::Action::none)
    notes::service(Native::state().notebook);
  auto& mapOwner = Native::state();
  const bool mapsOpen = mapOwner.page == shell::Page::app && mapOwner.selection == shell::mapsApp;
  changed = maps::service(mapOwner.map, mapsOpen,
                          mapOwner.phone.controlsCall() || mapOwner.shade.open, inputNowMs) || changed;
  if (mapOwner.internet.pending == online::Action::toggleWifi) {
    mapOwner.settingsAction = settings::Item::wifi;
    mapOwner.internet.pending = online::Action::none;
  }
  const bool wifiSwitch = mapOwner.settingsAction == settings::Item::wifi;
  apps::applySettingsContacts<Native>();
  if (auto* internet = online::service()) {
    auto& m = mapOwner.internet;
    const bool wasOn = m.wifiOn;
    m.wifiOn = mapOwner.preferences.wifi == radio::State::on;
    if (wifiSwitch && m.wifiPage()) {
      m.notice = mapOwner.preferences.error == settings::Error::none ? nullptr :
                 settings::errorMessage(mapOwner.preferences.error);
      if (!wasOn && m.wifiOn) m.pending = online::Action::scan;
    }
    m.cellular = mapOwner.preferences.cellularEnabled;
    m.registered = mapOwner.cellular.sim == cellular::Sim::ready &&
                    cellular::registered(mapOwner.cellular.network);
    const auto view = m.screen;
    const bool busy = m.busy;
    const bool scan = m.scanning;
    const bool joining = *m.connecting != 0;
    changed = internet->poll(m, inputNowMs, mapOwner.powerAction != shell::PowerAction::none ||
                            Native::terminalFrameId(), mapOwner.phone.controlsCall()) || changed;
    if (view != m.screen || busy != m.busy || scan != m.scanning || wasOn != m.wifiOn ||
        (m.wifiPage() && joining != (*m.connecting != 0))) mapOwner.phone.invalidateControls();
  }
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  apps::applyMessageActions<Native>(changed);
#endif
  if (Native::messagesEnabled() && Native::state().powerAction != shell::PowerAction::none &&
      Native::state().powerMessage == nullptr && Native::readBattery().supply != power::Supply::battery) {
    Native::executePowerAction();
    shell::updateStatus(Native::state(), Native::clockNowMs());
    Native::renderScreen(true);
    Native::describeScreen();
    return;
  }
  changed = Native::updateCellular(Native::millis()) || changed;
  auto& screen = Native::state();
  const bool stopping = !screen.preferences.cellularEnabled && !Native::modemStopped();
  if (screen.cellularStopping != stopping) {
    screen.cellularStopping = stopping;
    changed = true;
  }
  if (screen.phone.controlsCall()) screen.shade.open = false;
#ifdef ATLAS_USB_GADGET
  // The modem may have interrupted Gadget after input was dispatched.
  changed = gadget::sync(screen, Native::gadgetApp()) || changed;
#endif
#ifndef ATLAS_SMS_BENCH
  changed = Native::updateCompose() || changed;
#endif
#if defined(ATLAS_LITTLEFS_PRODUCTION)
  apps::reconcileSms<Native>(previousSmsReceived, previousSmsSendResult,
                              previousSmsReceiveResult, changed);
#else
  if (previousSmsCount != Native::smsHistory().count) {
    shell::refreshLegacy(Native::state());
    changed = (Native::state().selection == shell::messagesApp) || changed;
  }
#endif
#ifdef ATLAS_SMS_BENCH
  if (Native::showSmsBenchResult() && Native::state().selection == shell::messagesApp &&
      (Native::state().page == shell::Page::app || Native::state().page == shell::Page::messageDetail)) changed = true;
#endif
#ifdef ATLAS_STANDBY_TRIAL
  if (Native::resleepAfterSms()) {
    const auto elapsed = Native::clockNowMs() - Native::cellularWakeMs();
    if (elapsed >= 15000 || Native::state().phone.controlsCall() ||
        Native::state().battery.supply != power::Supply::battery ||
        Native::smsService().receiveResult() == messages::ChangeResult::writeFailed ||
        Native::smsService().receiveResult() == messages::ChangeResult::full) {
      Native::resleepAfterSms() = false;
    } else if (elapsed >= 5000 && Native::state().unreadCount > Native::unreadAtSleep() &&
               Native::standbyReady() && Native::state().page == shell::Page::home &&
               Native::state().powerAction == shell::PowerAction::none) {
      Native::resleepAfterSms() = false;
      Native::state().powerAction = shell::PowerAction::sleep;
    }
  }
#endif
  if (Native::state().phone.controlsCall() && Native::state().powerAction != shell::PowerAction::none) {
    Native::state().powerAction = shell::PowerAction::none;
    Native::state().powerMessage = "Call in progress";
    Native::powerQuiesce().reset();
    changed = true;
  }
  if (Native::state().powerAction != shell::PowerAction::none) {
    // Local storage commits are synchronous. Explicitly defer while an
    // action is queued or the modem still has work or a rail shutdown.
    bool modemIdle = Native::modemStopped();
#ifdef ATLAS_STANDBY_TRIAL
    if (Native::registeredSleepRequested()) modemIdle = Native::standbyReady();
#endif
    const bool idle = modemIdle && (!online::service() || online::service()->idle()) && (!maps::port() || maps::port()->idle()) &&
                      Native::state().contactAction == shell::ContactAction::none &&
                      !Native::state().compose.sendRequested;
    const auto quiesced = Native::powerQuiesce().check(Native::millis(), idle);
    if (quiesced == power::QuiesceResult::ready) {
      Native::executePowerAction();
    } else if (quiesced == power::QuiesceResult::waiting) {
      if (Native::state().powerMessage == nullptr || std::strcmp(Native::state().powerMessage, "Finishing activity...") != 0) {
        Native::state().page = shell::Page::power;
        Native::state().powerMessage = "Finishing activity...";
        shell::updateStatus(Native::state(), Native::clockNowMs());
        Native::renderScreen(true);
      }
      Native::delay(10);
      return;
    } else {
      Native::state().powerAction = shell::PowerAction::none;
      Native::state().page = shell::Page::power;
      Native::state().powerMessage = "Still busy. Try again.";
      Native::serial().println("power quiesce timeout");
    }
    shell::updateStatus(Native::state(), Native::clockNowMs());
    Native::renderScreen(true);
    Native::describeScreen();
    return;
  }
  Native::powerQuiesce().reset();
  const bool openPower = previousPage != shell::Page::power && Native::state().page == shell::Page::power;
  const bool statisticsOpen = Native::state().page == shell::Page::statistics;
  const unsigned long interval = power::batteryPollInterval(Native::state().preferences.saved.batterySaver);
  const unsigned long elapsed = Native::millis() - Native::lastBatterySample();
  if (openPower || elapsed >= interval) {
#ifdef ATLAS_SETTINGS_BENCH
    if (!openPower) {
      Native::serial().printf("battery periodic interval_ms=%lu elapsed_ms=%lu\n", interval, elapsed);
    }
#endif
    changed = (Native::refreshBattery() && (Native::state().page == shell::Page::power ||
        Native::state().page == shell::Page::battery || statisticsOpen)) || changed;
  }
  const bool statusChanged = shell::updateStatus(Native::state(), Native::clockNowMs());
  const bool shadeChanged = previousShade != screen.shade.open;
  if (shadeChanged || (screen.shade.open && screen.unreadCount != previousUnread) ||
      (statusChanged && (screen.page == shell::Page::dateTime || screen.shade.open))) changed = true;
  if (changed || statusChanged) {
    const auto& phone = Native::state().phone;
    Native::renderScreen(shadeChanged || previousPage != screen.page,
                         !changed && phone.controlsEpoch() == phone.displayedEpoch());
    Native::describeScreen();
  }
  Native::delay(10);
}
}  // namespace runtime

#undef ATLAS_RUNTIME_INLINE
