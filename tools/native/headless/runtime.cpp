#include "../runtime_hooks.h"
#include "../map_preview.h"

namespace {
void tick() {
  now64 += 10;
  now32 += 10;
  runtime::tick<NativeRuntimeBinding>();
  trace.clear();
}

bool command(const std::string& line) {
  std::istringstream in(line);
  std::string op, arg;
  in >> op;
  if (op == "key") {
    if (!(in >> arg)) return false;
    char key = arg == "enter" ? '\n' : arg == "back" ? '\b' : arg.size() == 1 ? arg[0] : 0;
    if (!key) return false;
    for (bool down : {true, false}) {
      inputDispatcher.pushKey(now64, 1, key, down, us++, state.phone.controlsEpoch());
      tick();
    }
  } else if (op == "tap") {
    int x, y;
    if (!(in >> x >> y) || x < 0 || x >= 240 || y < 0 || y >= 320) return false;
    for (bool down : {true, false}) {
      inputDispatcher.pushTouch(now64, x, y, down, us++, state.phone.displayedEpoch());
      tick();
    }
  } else if (op == "map-check") {
    if (!(in >> arg) || state.page != shell::Page::app || state.selection != shell::mapsApp)
      return false;
    const auto& app = state.map;
    using maps::Status;
    if (arg == "saved" || arg == "empty")
      return app.screen == maps::Screen::saved && app.available &&
             app.book.count == (arg == "saved" ? 1u : 0u);
    if (app.screen != maps::Screen::navigation) return false;
    if (arg == "route") return app.result.status == Status::ready && app.result.metres > 0;
    if (arg == "waiting") return app.result.status == Status::waiting;
    if (arg == "missing") return app.result.status == Status::noMap;
    return arg == "damaged" && app.result.status == Status::damaged;
  } else if (op == "tick") {
    tick();
  } else if (op == "fail-frame") {
    failFrame = true;
  } else if (op == "fixture-sms") {
    messages::Message message;
    std::strcpy(message.address, "+15550100001");
    std::strcpy(message.body, "Synthetic inbox");
    if (!(in >> message.deliveryId) || !message.deliveryId) return false;
    bool duplicate = false;
    if (recordsAdapter->receive(message, duplicate) != messages::ChangeResult::saved) return false;
    if (refreshSmsHistory() != records::Status::ok) return false;
  } else if (op == "check-devices") {
    const auto unknown = shell::LinkState::unavailable;
    if (!state.keyboardAvailable || !state.touchAvailable || state.voiceAvailable ||
        state.status.wifi != unknown || state.status.bluetooth != unknown ||
        state.status.cellular != unknown || state.status.battery != -1 ||
        state.battery.supply != power::Supply::unknown ||
        state.battery.charge != power::Charge::unknown ||
        state.statistics.heapTotalBytes || state.statistics.psramTotalBytes ||
        state.statistics.nvs.totalEntries || messagesEnabled() ||
        smsService.sendResult() != messages::SendResult::idle) return false;
    for (const auto& radio : {wifiControl, bluetoothControl}) {
      if (radio.set(true).applied || radio.set(false).applied ||
          radio.observe() != radio::State::unavailable) return false;
    }
    for (auto action : {shell::PowerAction::sleep, shell::PowerAction::shutdown}) {
      state.powerAction = action;
      tick();
      if (state.powerAction != shell::PowerAction::none || !state.powerMessage ||
          std::strcmp(state.powerMessage, "Power unavailable") != 0 || terminalFrameId) return false;
    }
    std::cout << "Devices unavailable, local input ready\n";
  } else if (op == "metrics") {
    char lineBuffer[160];
    diagnostics::formatMemory(lineBuffer, sizeof(lineBuffer), now64, {});
    std::cout << lineBuffer;
  } else {
    return false;
  }
  std::cout << shell::pageName(state) << " selection=" << state.selection
            << " contacts=" << state.contactBook.count << " messages=" << state.messageTotal
            << " unread=" << state.unreadCount << " frames=" << completedFrames
            << " failed=" << failedFrames << '\n';
  return true;
}
}

int main(int argc, char** argv) {
  if (argc != 3) {
    std::cerr << "Usage: atlas_headless PRIVATE_BLOBS PRIVATE_RECORDS\n";
    return 2;
  }
  hoststorage::PrivateFiles blobs(argv[1]), files(argv[2]);
  if (files.ready() != records::Status::ok || !hoststorage::bindBlobFiles(&blobs)) {
    std::cerr << "Private storage unavailable\n";
    return 1;
  }
  records::MessageStore messages(files);
  records::Tombstones tombstones(files);
  records::LittleFsSmsRecords adapter(messages, &tombstones);
  store = &messages;
  recordsAdapter = &adapter;
  preview::MapPort mapPreview;
  maps::port() = &mapPreview;
  runtime::start<NativeRuntimeBinding>();
  std::cout << "Jstn OS headless: synthetic input/clock/frames, modem and power unavailable\n";
  std::string line;
  int result = 0;
  while (std::getline(std::cin, line)) {
    if (!command(line)) {
      std::cerr << "Command failed\n";
      result = 2;
      break;
    }
  }
  hoststorage::bindBlobFiles(nullptr);
  return result;
}
