// Scripted shell/service fixture only. No copied Arduino loop or device runtime.
#include "fixture_storage.h"
#include "shell/input_dispatch.h"
#include "shell/render_queue.h"

#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {
using Fields = std::map<std::string, std::string>;

void require(bool ok, const std::string& message) {
  if (!ok) throw std::runtime_error(message);
}

std::string word(std::istringstream& in) {
  std::string value;
  require(static_cast<bool>(in >> value), "missing argument");
  return value;
}

uint64_t number(std::istringstream& in, uint64_t maximum) {
  const auto token = word(in);
  require(!token.empty() && token.find_first_not_of("0123456789") == std::string::npos,
          "expected unsigned integer");
  const auto value = std::stoull(token);
  require(value <= maximum, "integer out of range");
  return value;
}

int16_t coordinate(std::istringstream& in) {
  const auto token = word(in);
  size_t end = 0;
  const auto value = std::stol(token, &end);
  require(end == token.size() && value >= -32768 && value <= 32767,
          "coordinate out of range");
  return static_cast<int16_t>(value);
}

void end(std::istringstream& in) {
  std::string extra;
  require(!(in >> extra), "unexpected argument: " + extra);
}

std::string rest(std::istringstream& in) {
  std::string value;
  std::getline(in >> std::ws, value);
  return value;
}

char keyValue(const std::string& value) {
  if (value == "ENTER") return '\n';
  if (value == "BACK") return '\b';
  if (value == "SPACE") return ' ';
  if (value == "UP") return 'w';
  if (value == "DOWN") return 's';
  require(value.size() == 1 && value[0] >= ' ' && value[0] <= '~', "unknown key");
  return value[0];
}

std::string quote(const std::string& value) {
  std::string result = "\"";
  const char* hex = "0123456789abcdef";
  for (unsigned char c : value) {
    if (c == '"' || c == '\\') { result += '\\'; result += static_cast<char>(c); }
    else if (c < 32 || c >= 127) {
      result += "\\u00";
      result += hex[c >> 4]; result += hex[c & 15];
    } else result += static_cast<char>(c);
  }
  return result + '"';
}

const char* loadName(contacts::LoadResult result) {
  switch (result) {
    case contacts::LoadResult::ready: return "ready";
    case contacts::LoadResult::empty: return "empty";
    case contacts::LoadResult::error: return "error";
  }
  return "invalid";
}

class Harness {
 public:
  void execute(const std::string& line) {
    std::istringstream in(line);
    const auto op = word(in);
    require(op == "boot" || booted_, "boot must be the first command");
    if (op == "expect") {
      const auto field = word(in);
      const auto expected = rest(in);
      const auto values = observe();
      const auto found = values.find(field);
      require(found != values.end(), "unknown observation: " + field);
      require(found->second == expected, field + ": expected " + quote(expected) +
              ", got " + quote(found->second));
      ++assertions_;
      return;
    }
    if (op == "boot") {
      const auto mode = word(in); end(in);
      require(mode == "unavailable" || mode == "error", "boot mode must be unavailable or error");
      shell::start(state_, mode == "error" ? failedProbe : nullptr);
      state_.contactsResult = contacts::load(state_.contactBook);
      dispatcher_.reset(); nowMs_ = 0; resync_ = 0;
      render_.reset(new shell::RenderQueue); active_ = false;
      lastFrame_ = 0; frameResult_ = "none"; terminalOK_ = false;
      completionAccepted_ = false; push_ = 0; booted_ = true;
    } else if (op == "advance") {
      const auto delta = number(in, std::numeric_limits<uint64_t>::max() - nowMs_);
      end(in); nowMs_ += delta;
    } else if (op == "press") {
      const auto value = keyValue(word(in)); end(in); press(value);
    } else if (op == "text") {
      const auto value = rest(in);
      for (const unsigned char c : value) {
        require(c >= ' ' && c <= '~', "text must be printable ASCII"); press(static_cast<char>(c));
      }
    } else if (op == "tap") {
      const auto x = coordinate(in), y = coordinate(in); end(in);
      require(dispatcher_.empty(), "drain queued inputs before tap");
      dispatcher_.pushTouch(nowMs_, x, y, true);
      dispatcher_.pushTouch(nowMs_, x, y, false); drain();
    } else if (op == "key") {
      const auto code = number(in, 255); const auto value = keyValue(word(in));
      const bool down = number(in, 1) != 0; end(in);
      push_ = static_cast<unsigned>(dispatcher_.pushKey(nowMs_, static_cast<uint8_t>(code), value, down));
    } else if (op == "touch") {
      const auto x = coordinate(in), y = coordinate(in);
      const bool down = number(in, 1) != 0; end(in);
      push_ = static_cast<unsigned>(dispatcher_.pushTouch(nowMs_, x, y, down));
    } else if (op == "drain") {
      end(in); drain();
    } else if (op == "storage") {
      const auto mode = word(in); end(in);
      require(mode == "ok" || mode == "write-error" || mode == "read-error" || mode == "corrupt",
              "unknown storage mode");
      fixture::failWrites(mode == "write-error"); fixture::failReads(mode == "read-error");
      if (mode == "corrupt") fixture::corruptContacts();
    } else if (op == "service") {
      const auto name = word(in); end(in);
      if (name == "contacts") shell::applyContactAction(state_, contacts::storageKey);
      else if (name == "reload") state_.contactsResult = contacts::load(state_.contactBook);
      else if (name == "time") shell::applyTime(state_, nowMs_);
      else if (name == "status") shell::updateStatus(state_, nowMs_);
      else throw std::runtime_error("unknown fixture service");
    } else if (op == "compose") {
      const auto action = word(in);
      if (action == "begin") {
        end(in);
        require(state_.compose.sendRequested, "no compose intent");
        state_.compose.sendRequested = false; state_.compose.sending = true;
        state_.compose.sendGeneration = state_.appGeneration;
      } else {
        require(action == "result", "unknown compose action");
        const auto generation = number(in, UINT32_MAX); end(in);
        // Inject a synthetic completion's generation into a disposable candidate.
        auto candidate = state_;
        candidate.compose.sendGeneration = static_cast<uint32_t>(generation);
        completionAccepted_ = shell::acceptsComposeCompletion(candidate);
        if (completionAccepted_) {
          state_.compose.sending = false;
          state_.compose.feedback = "Fixture: modem unavailable";
        }
      }
    } else if (op == "frame") {
      frame(in);
    } else throw std::runtime_error("unknown command: " + op);
  }

  Fields observe() const {
    const auto lines = shell::formatStatus(state_.status);
    const auto& counts = dispatcher_.counters();
    const auto flag = [](bool value) { return value ? "1" : "0"; };
    return {{"page", shell::pageName(state_)}, {"selection", std::to_string(state_.selection)},
      {"generation", std::to_string(state_.appGeneration)}, {"now_ms", std::to_string(nowMs_)},
      {"modem", state_.modem == shell::StartupOutcome::failed ? "error" : "unavailable"},
      {"status.first", lines.first}, {"status.second", lines.second},
      {"key.down", flag(state_.keyDown)}, {"key.code", std::to_string(state_.keyCode)},
      {"key.value", std::to_string(static_cast<unsigned char>(state_.keyValue))},
      {"touch.down", flag(state_.touchDown)}, {"touch.x", std::to_string(state_.touchX)},
      {"touch.y", std::to_string(state_.touchY)}, {"text", state_.text},
      {"contacts.count", std::to_string(state_.contactBook.count)},
      {"contacts.result", loadName(state_.contactsResult)},
      {"contact.name", state_.contactForm.name}, {"contact.number", state_.contactForm.number},
      {"contact.pending", flag(state_.contactAction != shell::ContactAction::none)},
      {"contact.feedback", state_.contactMessage ? state_.contactMessage : ""},
      {"blobs", std::to_string(fixture::blobCount())},
      {"compose.body", state_.compose.body}, {"compose.pending", flag(state_.compose.sendRequested)},
      {"compose.sending", flag(state_.compose.sending)},
      {"compose.accepted", flag(completionAccepted_)},
      {"compose.feedback", state_.compose.feedback ? state_.compose.feedback : ""},
      {"queue.size", std::to_string(dispatcher_.size())}, {"queue.push", std::to_string(push_)},
      {"queue.dispatched", std::to_string(counts.dispatched)},
      {"queue.dropped", std::to_string(counts.dropped)},
      {"queue.expired", std::to_string(counts.expired)},
      {"queue.coalesced", std::to_string(counts.coalesced)},
      {"queue.resyncs", std::to_string(counts.resyncs)}, {"resync", std::to_string(resync_)},
      {"frame.id", std::to_string(lastFrame_)}, {"frame.active", flag(active_)},
      {"frame.page", active_ ? shell::pageName(frame_.state) : ""},
      {"frame.contact_feedback", active_ && frame_.state.contactMessage ? frame_.state.contactMessage : ""},
      {"frame.full", flag(active_ && frame_.request.full)},
      {"frame.result", frameResult_}, {"frame.terminal_ok", flag(terminalOK_)}};
  }

  size_t assertions() const { return assertions_; }

 private:
  static bool failedProbe() { return false; } // Explicit synthetic startup failure.
  static shell::DrainControl deliver(const shell::InputEvent& event, void* context) {
    auto& self = *static_cast<Harness*>(context);
    if (event.type == shell::InputType::key)
      shell::keyboardEvent(self.state_, event.code, event.value, event.active);
    else shell::touchEvent(self.state_, event.x, event.y, event.active);
    return shell::DrainControl::next;
  }
  void drain() {
    dispatcher_.drain(nowMs_, shell::InputDispatcher::maxDrainPerTick, deliver, this);
    resync_ = dispatcher_.consumeResync();
    // Same held-state recovery contract as the current board consumer; not its loop.
    if (resync_ & shell::InputDispatcher::resyncKey) state_.keyDown = false;
    if (resync_ & shell::InputDispatcher::resyncTouch) state_.touchDown = false;
  }
  void press(char value) {
    require(dispatcher_.empty(), "drain queued inputs before press/text/tap");
    dispatcher_.pushKey(nowMs_, 0, value, true);
    dispatcher_.pushKey(nowMs_, 0, value, false); drain();
  }
  void frame(std::istringstream& in) {
    const auto action = word(in);
    if (action == "submit") {
      const auto mode = word(in); end(in);
      require(mode == "full" || mode == "partial" || mode == "sleep", "unknown frame mode");
      shell::FrameRequest request;
      request.submittedUs = static_cast<uint32_t>(nowMs_ * 1000);
      request.full = mode == "full";
      if (mode == "sleep") request.terminal = shell::PowerAction::sleep;
      lastFrame_ = render_->submit(state_, request);
    } else if (action == "take") {
      end(in); active_ = render_->take(frame_);
    } else {
      require(action == "finish" && active_, "no active frame or unknown frame action");
      const auto result = word(in); const auto expected = number(in, UINT32_MAX); end(in);
      shell::FrameResult outcome;
      if (result == "complete") outcome = shell::FrameResult::complete;
      else if (result == "busy-timeout") outcome = shell::FrameResult::busyTimeout;
      else if (result == "busy-missing") outcome = shell::FrameResult::busyMissing;
      else if (result == "deadline") outcome = shell::FrameResult::deadline;
      else throw std::runtime_error("unknown frame result");
      frameResult_ = result;
      terminalOK_ = shell::terminalSucceeded(static_cast<uint32_t>(expected), frame_.request,
                                             outcome, static_cast<uint32_t>(nowMs_ * 1000));
    }
  }
  shell::State state_;
  shell::InputDispatcher dispatcher_;
  std::unique_ptr<shell::RenderQueue> render_{new shell::RenderQueue};
  shell::FrameSnapshot frame_;
  uint64_t nowMs_ = 0;
  size_t assertions_ = 0;
  unsigned push_ = 0;
  uint8_t resync_ = 0;
  uint32_t lastFrame_ = 0;
  bool active_ = false, terminalOK_ = false, completionAccepted_ = false, booted_ = false;
  std::string frameResult_ = "none";
};
}

int main(int argc, char** argv) {
  if (argc != 2) { std::cerr << "usage: atlas_shell_harness SCENARIO\n"; return 2; }
  size_t lineNumber = 0;
  try {
    std::ifstream input(argv[1]); require(input.is_open(), "cannot open scenario");
    Harness harness;
    std::cout << "{\"scope\":\"shell-service-fixture\",\"devices\":\"none\","
                 "\"storage\":\"synthetic-memory\",\"frames\":\"logical-snapshot-fixture\"}\n";
    std::string line;
    while (std::getline(input, line)) {
      ++lineNumber;
      if (line.find_first_not_of(" \t\r") == std::string::npos ||
          line[line.find_first_not_of(" \t\r")] == '#') continue;
      if (!line.empty() && line.back() == '\r') line.pop_back();
      harness.execute(line);
      std::cout << "{\"line\":" << lineNumber << ",\"command\":" << quote(line);
      for (const auto& item : harness.observe()) std::cout << ',' << quote(item.first) << ':' << quote(item.second);
      std::cout << "}\n";
    }
    require(!input.bad(), "scenario read error");
    require(harness.assertions() != 0, "scenario has no assertions");
    std::cout << "{\"result\":\"pass\",\"assertions\":" << harness.assertions() << "}\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "FAIL line " << lineNumber << ": " << error.what() << '\n'; return 1;
  }
}
