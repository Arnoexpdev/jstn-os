#include <cassert>
#include <cstring>

#include "../src/shell/render_queue.h"

int main() {
  using namespace shell;
  RenderQueue queue;
  FrameSnapshot active;
  State state;
  messages::History history;
  history.count = 1;
  std::strcpy(history.entries[0].body, "Original");
  state.history = &history;
  char feedback[64] = "Original feedback";
  state.compose.feedback = feedback;
  state.powerMessage = feedback;
  state.timeMessage = feedback;
  state.contactMessage = feedback;

  FrameRequest routine;
  routine.full = true;
  routine.hasInput = true;
  routine.inputUs = 17;
  assert(queue.submit(state, routine) == 1);
  FrameRequest status;
  status.statusOnly = true;
  assert(queue.submit(state, status) == 2);

  std::strcpy(history.entries[0].body, "Live mutation");
  std::strcpy(feedback, "Live mutation");
  assert(queue.take(active));
  assert(active.request.id == 2);
  assert(active.request.full && !active.request.statusOnly);
  assert(active.request.hasInput && active.request.inputUs == 17);
  assert(active.state.history != state.history);
  assert(std::strcmp(active.state.history->entries[0].body, "Original") == 0);
  assert(std::strcmp(active.state.compose.feedback, "Original feedback") == 0);
  assert(std::strcmp(active.state.powerMessage, "Original feedback") == 0);
  assert(std::strcmp(active.state.timeMessage, "Original feedback") == 0);
  assert(std::strcmp(active.state.contactMessage, "Original feedback") == 0);

  FrameRequest critical;
  critical.full = true;
  critical.terminal = PowerAction::shutdown;
  critical.submittedUs = UINT32_MAX - 100;
  state.powerFace = PowerFace::orbit;
  assert(queue.submit(state, critical) == 3);
  state.powerFace = PowerFace::alpine;
  assert(queue.submit(state, routine) == 0);
  assert(queue.submit(state, critical) == 0);
  queue.cancel(2);
  assert(std::strcmp(active.state.history->entries[0].body, "Original") == 0);
  assert(queue.take(active));
  assert(active.request.id == 3 && active.request.terminal == PowerAction::shutdown);
  assert(active.state.powerFace == PowerFace::orbit);
  assert(!queue.take(active));
  assert(std::strcmp(active.state.history->entries[0].body, "Live mutation") == 0);
  assert(std::strcmp(active.state.compose.feedback, "Live mutation") == 0);

  const uint32_t deadline = critical.submittedUs + terminalFrameDeadlineUs;
  assert(!terminalExpired(critical.submittedUs, deadline - 1));
  assert(terminalExpired(critical.submittedUs, deadline));
  assert(terminalSucceeded(3, active.request, FrameResult::complete, deadline - 1));
  assert(!terminalSucceeded(3, active.request, FrameResult::complete, deadline));
  assert(!terminalSucceeded(4, active.request, FrameResult::complete, deadline - 1));
  assert(!terminalSucceeded(3, status, FrameResult::complete, deadline - 1));
  assert(!terminalSucceeded(3, active.request, FrameResult::busyTimeout, deadline - 1));
  assert(!terminalSucceeded(3, active.request, FrameResult::busyMissing, deadline - 1));
  assert(!terminalSucceeded(3, active.request, FrameResult::deadline, deadline - 1));

  assert(queue.submit(state, routine) == 4);
  assert(queue.submit(state, critical) == 5);
  queue.cancel(5);
  assert(!queue.take(active));
  state.history = nullptr;
  state.compose.feedback = nullptr;
  assert(queue.submit(state, status) == 6);
  assert(queue.take(active));
  assert(!active.state.history && !active.state.compose.feedback);
}
