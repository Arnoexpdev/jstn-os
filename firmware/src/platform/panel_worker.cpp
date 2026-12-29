#include "../shell/render_worker.h"

#include <Arduino.h>
#include <esp_timer.h>
#include <freertos/semphr.h>

#include "../platform/display.h"
#include "../shell/view.h"

namespace {
constexpr uint32_t kStackBytes = 4096;
StaticSemaphore_t mutexStorage;
StaticTask_t taskStorage;
StackType_t taskStack[kStackBytes / sizeof(StackType_t)];
SemaphoreHandle_t mutex;
TaskHandle_t worker;
shell::RenderQueue queue;
shell::FrameSnapshot active;
shell::FrameCompletion completion{};
bool completed = false;

uint32_t nowUs() {
  return static_cast<uint32_t>(esp_timer_get_time());
}

void run(void*) {
  display::setup();
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    xSemaphoreTake(mutex, portMAX_DELAY);
    const bool ready = !completed && queue.take(active);
    xSemaphoreGive(mutex);
    if (!ready) continue;

    auto request = active.request;
    if (!request.statusOnly && request.terminal == shell::PowerAction::none)
      request.displayed = shell::displayedMessages(active.state);
    const bool terminal = request.terminal != shell::PowerAction::none;
    const uint32_t started = nowUs();
    auto result = shell::FrameResult::deadline;
    bool full = request.full;
    uint32_t busyUs = 0;
    if (!terminal || !shell::terminalExpired(request.submittedUs, started)) {
      full = shell::render(active.state, full, request.statusOnly, request.terminal);
      if (terminal) display::powerOff();
      const auto status = display::finishFrame();
      busyUs = status.maxBusyUs;
      if (status.timedOut) result = shell::FrameResult::busyTimeout;
      else if (!status.busySeen) result = shell::FrameResult::busyMissing;
      else result = shell::FrameResult::complete;
    }
    active.state.internet.password.hide();
    const uint32_t finished = nowUs();
    if (terminal && shell::terminalExpired(request.submittedUs, finished)) {
      result = shell::FrameResult::deadline;
    }

    xSemaphoreTake(mutex, portMAX_DELAY);
    completion = {request, result, active.state.page, active.state.selection,
                  started, finished, busyUs, uxTaskGetStackHighWaterMark(nullptr), full};
    completed = true;
    xSemaphoreGive(mutex);
  }
}
}

namespace shell {
bool startRenderer() {
  mutex = xSemaphoreCreateMutexStatic(&mutexStorage);
  worker = xTaskCreateStaticPinnedToCore(run, "panel", kStackBytes, nullptr, 1,
                                         taskStack, &taskStorage, ARDUINO_RUNNING_CORE);
  return worker != nullptr;
}

uint32_t submitFrame(const State& state, FrameRequest request) {
  if (!worker) return 0;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const uint32_t id = queue.submit(state, request);
  xSemaphoreGive(mutex);
  if (id) xTaskNotifyGive(worker);
  return id;
}

void cancelPendingFrame(uint32_t id) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  queue.cancel(id);
  xSemaphoreGive(mutex);
}

bool takeFrameCompletion(FrameCompletion& result) {
  if (!worker) return false;
  xSemaphoreTake(mutex, portMAX_DELAY);
  const bool ready = completed;
  if (ready) {
    result = completion;
    completed = false;
  }
  xSemaphoreGive(mutex);
  if (ready) xTaskNotifyGive(worker);
  return ready;
}
}
