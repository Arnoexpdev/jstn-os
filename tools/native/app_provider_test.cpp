#include "apps/compose.h"
#include "apps/phone.h"
#include "diagnostics/provider.h"
#include <cassert>
#include <cstring>

struct Sms {
  bool ready() const { return true; }
  bool requestSend(const char*, const char*) { return true; }
  messages::SendResult sendResult() const { return messages::SendResult::sent; }
};
struct Sink {
  int available = 0;
  size_t accepted = 0;
  unsigned calls = 0;
  int availableForWrite() const { return available; }
  size_t write(const char*, size_t) { ++calls; return accepted; }
};

int main() {
  shell::State state;
  Sms sms;
  state.page = shell::Page::composeMessage;
  state.compose.sendRequested = true;
  std::strcpy(state.compose.recipient, "+15550100001");
  std::strcpy(state.compose.body, "synthetic");
  auto yes = [] { return true; };
  auto no = [] { return false; };
  assert(apps::updateCompose(state, sms, yes, yes));
  assert(std::strcmp(state.compose.feedback, "Message history is full") == 0);
  state.compose.sendRequested = true;
  assert(apps::updateCompose(state, sms, yes, no));
  ++state.appGeneration;
  assert(!apps::updateCompose(state, sms, yes, no));
  assert(state.compose.sending && state.compose.body[0]);
  std::strcpy(state.phone.draft().number, "+15550100001");
  assert(state.phone.request(cellular::PhoneAction::dial, state.appGeneration));
  auto action = apps::applyPhone(state, [](cellular::PhoneAction, const char*) { return false; },
      [](cellular::PhoneAction, bool accepted) { assert(!accepted); },
      [](cellular::VoiceObservation, const char*) { assert(false); });
  assert(action == cellular::PhoneAction::dial && state.phoneFeedback);

  Sink sink;
  assert(!diagnostics::tryWrite(sink, "abc", 3) && !sink.calls);
  sink.available = 3;
  sink.accepted = 2;
  assert(!diagnostics::tryWrite(sink, "abc", 3));
  sink.accepted = 3;
  assert(diagnostics::tryWrite(sink, "abc", 3));
  char line[220];
  diagnostics::MemorySample sample;
  diagnostics::formatMemory(line, sizeof(line), 42, sample);
  assert(!std::strcmp(line, "perf t_ms=42 metric=memory state=unavailable\n"));
  sample.known = true;
  sample.freeBytes = 123;
  sample.stackMinimumBytes = 456;
  diagnostics::formatMemory(line, sizeof(line), 42, sample);
  assert(!std::strcmp(line, "perf t_ms=42 metric=memory internal_free=123 internal_min=0 largest=0"
                            " psram=unavailable psram_free=0 psram_total=0 stack_min=456 collect_us=0\n"));
}
