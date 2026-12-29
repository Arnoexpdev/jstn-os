#include "runtime_hooks.h"
#ifdef ATLAS_RUNTIME_REFERENCE_ENTRY
#include ATLAS_RUNTIME_REFERENCE_ENTRY
#else
#include "runtime-entry.inc"
#endif

#ifdef ATLAS_USB_GADGET
#include "gadget_runtime.h"
#endif

int main(int argc, char** argv) {
 assert(argc == 2); const std::string scenario = argv[1];
 fixture::failReads(false); fixture::failWrites(false);
 if (scenario == "boot-failure") { inputAvailable = rendererAvailable = storageReady = false; sleepInProgress = 1; }
 setup();
#ifdef ATLAS_USB_GADGET
 if (scenario == "gadget") { checkGadgetRuntime(); return 0; }
#endif
 assert(sleepInProgress == 0);
 assert(state.keyboardAvailable == inputAvailable && state.touchAvailable == inputAvailable);
 if (scenario == "boot" || scenario == "boot-failure") {
   assert(bootFrameResolved == !rendererAvailable);
 } else {
   trace.clear(); framePending = false; state.powerAction = shell::PowerAction::none;
   if (scenario == "input") { state.page = shell::Page::input; state.focused = true; keyCount = 12; touchPending = true; }
   else if (scenario == "usb-power") { state.powerAction = shell::PowerAction::sleep; supplyBattery = false; }
   else if (scenario == "quiesce-wait" || scenario == "quiesce-timeout") { state.powerAction = shell::PowerAction::sleep; modemStopped = false; if (scenario == "quiesce-timeout") { powerQuiesce.check(now32 - 15000, false); } }
   else if (scenario == "quiesce-ready") { state.powerAction = shell::PowerAction::sleep; }
   else if (scenario == "call-power") { state.phone.setActive(); state.powerAction = shell::PowerAction::sleep; }
   else if (scenario == "compose") { composeChanged = true; }
   else if (scenario == "sms") { notifySms = true; state.selection = shell::messagesApp; }
   else if (scenario == "sms-storage-failure") { notifySms = true; storageReady = false; }
   else if (scenario == "frame-complete") { terminalFrameId = 7; finishFrame = true; }
   else if (scenario == "time-apply") { state.timeApply = true; }
   else if (scenario == "resync-touch") { state.page = shell::Page::touchTest; state.touchDown = true; inputDispatcher.pushTouch(0,20,110,true); now64 = 5000; }
   else if (scenario == "quiesce-wrap") { state.powerAction = shell::PowerAction::sleep; modemStopped = false; powerQuiesce.check(0xfffffff0U, false); now32 = 20; }
   else if (scenario == "sleep-touch") {
     // First press was the sleep gesture. A held finger continues to move.
     inputDispatcher.pushTouch(now64, 20, 110, true);
     inputDispatcher.drain(now64, 1, nullptr, nullptr);
     terminalAction = shell::PowerAction::sleep;
     terminalFrameId = 7;
     inputDispatcher.pushTouch(now64, 20, 111, true);
     loop();
     assert(!standbyFrameInterrupted);
     inputDispatcher.pushTouch(now64, 20, 111, false);
     inputDispatcher.pushTouch(now64, 20, 111, true);
     loop();
     assert(standbyFrameInterrupted);
     return 0;
   }
   else if (scenario == "pending-sms") {
     state.powerAction = shell::PowerAction::sleep;
     state.compose.sendRequested = true;
   }
   else if (scenario == "standby-write-failed") {
     smsService.result = messages::ChangeResult::writeFailed;
     resleepAfterSms = true;
     cellularWakeMs = now64 - 6000;
     state.unreadCount = 1;
     state.page = shell::Page::home;
     state.battery.supply = power::Supply::battery;
   }
   else if (scenario == "standby-expired") { resleepAfterSms = true; cellularWakeMs = now64 - 15000; }
   else if (scenario == "changed") { cellularChanged = true; }
   else if (scenario == "wrap") { now64 = (uint64_t(1) << 32) + 20; now32 = 20; lastBatterySample = 0xfffffff0UL; }
   else if (scenario == "terminal") { terminalFrameId = 7; keyCount = 2; touchPending = true; }
   else if (scenario == "resync") { state.page = shell::Page::keyboardTest; state.keyDown = true; inputDispatcher.pushKey(0, 1, 'a', true); now64 = 5000; }
   else if (scenario == "standby") { resleepAfterSms = true; cellularWakeMs = now64 - 6000; state.unreadCount = 1; state.page = shell::Page::home; state.battery.supply = power::Supply::battery; }
   else assert(scenario == "idle");
   loop();
   if (scenario == "input") { assert(keyIndex == 10); assert(inputDispatcher.counters().dispatched == 8); assert(state.length == 8); }
   if (scenario == "pending-sms") {
     assert(state.powerAction == shell::PowerAction::sleep && state.compose.sendRequested);
     assert(state.powerMessage && std::strcmp(state.powerMessage, "Finishing activity...") == 0);
   }
   if (scenario == "standby-write-failed") {
     assert(!resleepAfterSms && state.powerAction == shell::PowerAction::none);
     assert(std::find(trace.begin(), trace.end(), "power-execute") == trace.end());
   }
   if (scenario == "resync") assert(!state.keyDown);
   if (scenario == "resync-touch") assert(!state.touchDown);
   if (scenario == "call-power") assert(state.powerAction == shell::PowerAction::none);
   if (scenario == "quiesce-wrap") assert(state.powerAction == shell::PowerAction::sleep);
   if (scenario == "quiesce-wait") assert(state.powerAction == shell::PowerAction::sleep);
   if (scenario == "usb-power" || scenario == "quiesce-timeout" || scenario == "quiesce-ready") assert(state.powerAction == shell::PowerAction::none);
 }
 for (const auto& row : trace) std::cout << row << '\n';
 std::cout << "state page=" << int(state.page) << " length=" << state.length << " action=" << int(state.powerAction) << " key=" << state.keyDown << " touch=" << state.touchDown << " frame=" << framePending << " remaining=" << inputDispatcher.size() << '\n';
}
