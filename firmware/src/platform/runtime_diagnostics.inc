// ESP singleton diagnostics. Included once after the board clock and service state.
using diagnostics::Timing;
using diagnostics::elapsed32;
diagnostics::TimingStats timings[diagnostics::kTimingCount];
#ifndef ATLAS_DISABLE_CRASH_DIAGNOSTICS
diagnostics::CrashReport crashReport;
uint32_t crashReadUs = 0;
bool crashReportPending = false;

// Numeric context from the last completed render, captured by the SDK with
// the dump. It holds no UI text, contact data, or message data.
struct CrashBreadcrumb {
  uint32_t uptimeMs;
  uint32_t page;
  uint32_t selection;
  uint32_t heapLowBytes;
};
COREDUMP_DRAM_ATTR volatile CrashBreadcrumb crashLastRender{};
#endif
constexpr uint32_t kInternalHeap = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
constexpr uint32_t kExternalHeap = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
constexpr unsigned kMetricsLines = 3 + diagnostics::kTimingCount;
uint64_t bootHomeUs = 0;
bool bootFrameResolved = false;
uint32_t appBytes = 0;
uint32_t appSlotBytes = 0;
uint32_t lastModemPollUs = 0;
uint32_t firstFrameInputUs = 0;
uint32_t reportAtMs = 0;
uint32_t lastReportLineMs = 0;
unsigned reportLine = kMetricsLines;
unsigned wakeCount = 0;
int resetReasonCode = 0;
int wakeCauseCode = 0;
bool timingModem = false;
bool frameInput = false;
uint32_t terminalFrameId = 0;
uint32_t terminalSubmittedUs = 0;
shell::PowerAction terminalAction = shell::PowerAction::none;
char sleepSummary[160];
constexpr uint32_t kSleepingModemStopped = 0xa71a5101;
constexpr uint32_t kSleepingModemOn = 0xa71a5102;
RTC_NOINIT_ATTR volatile uint32_t sleepInProgress;

void recordEvent(diagnostics::Event event, int32_t detail = 0) {
  if (kStructuredLogging) logEvents.record(clockNowMs(), event, detail);
}

bool writeLog(const char* line, size_t size) {
  return diagnostics::tryWrite(atlasConsole(), line, size);
}

void reportSleepSummary() {
  if (sleepSummary[0] != '\0' && atlasConsole() &&
      writeLog(sleepSummary, std::strlen(sleepSummary))) {
    sleepSummary[0] = '\0';
  }
}

#ifndef ATLAS_DISABLE_CRASH_DIAGNOSTICS
void recoverCrashEvidence() {
  if (!kStructuredLogging) return;
  const auto startUs = esp_timer_get_time();
  crashReport = diagnostics::inspectCrash();
  crashReadUs = static_cast<uint32_t>(esp_timer_get_time() - startUs);
  crashReportPending = true;
  recordEvent(diagnostics::Event::crashRecovered,
              static_cast<int32_t>(crashReport.state));
}

void reportCrashEvidence() {
  if (!crashReportPending) return;
  char line[160];
  const auto length = diagnostics::formatCrashLine(
      line, sizeof(line), clockNowMs(), resetReasonCode, crashReadUs, crashReport);
  if (length > 0 && writeLog(line, length)) crashReportPending = false;
}
#endif

#ifdef ATLAS_CRASH_BENCH
[[gnu::noinline]] void triggerCrashFixture() {
  std::abort();
}

void pollCrashFixture() {
  constexpr char command[] = "ATLAS CRASH FIXTURE";
  static size_t matched = 0;
  for (unsigned i = 0; i < sizeof(command) && atlasConsole().available() > 0; ++i) {
    const int next = atlasConsole().read();
    if (next == '\n') {
      const bool trigger = matched == sizeof(command) - 1;
      matched = 0;
      if (!trigger) continue;
      if (crashReport.state != diagnostics::CrashRecovery::absent) {
        atlasConsole().println("crash fixture refused: dump partition is not blank");
        continue;
      }
      triggerCrashFixture();
    } else if (matched < sizeof(command) - 1 && next == command[matched]) {
      ++matched;
    } else {
      matched = sizeof(command);
    }
  }
}
#endif

uint32_t metricsTime() {
  return static_cast<uint32_t>(esp_timer_get_time());
}

void recordTiming(Timing timing, uint32_t startUs, uint32_t endUs) {
  if (kStructuredLogging) {
    timings[static_cast<size_t>(timing)].record(elapsed32(endUs, startUs));
  }
}

void noteFrameInput(bool changed, uint32_t startUs) {
  if (changed && !frameInput) {
    firstFrameInputUs = startUs;
    frameInput = true;
  }
}

void recordFrameCompletion(const shell::FrameCompletion& frame) {
  bootFrameResolved = true;
  if (frame.result != shell::FrameResult::complete || kStructuredLogging ||
      frame.request.terminal != shell::PowerAction::none) {
    const char* result = "complete";
    switch (frame.result) {
      case shell::FrameResult::complete: break;
      case shell::FrameResult::busyTimeout: result = "busy_timeout"; break;
      case shell::FrameResult::busyMissing: result = "busy_missing"; break;
      case shell::FrameResult::deadline: result = "deadline"; break;
    }
    char line[160];
    const int length = std::snprintf(
        line, sizeof(line),
        "display id=%lu result=%s full=%d queue_us=%lu frame_us=%lu busy_max_us=%lu stack_min=%lu\n",
        static_cast<unsigned long>(frame.request.id), result, frame.full,
        static_cast<unsigned long>(frame.startedUs - frame.request.submittedUs),
        static_cast<unsigned long>(frame.finishedUs - frame.startedUs),
        static_cast<unsigned long>(frame.busyUs), static_cast<unsigned long>(frame.stackMinimum));
    if (length > 0 && static_cast<size_t>(length) < sizeof(line)) {
      if (frame.result == shell::FrameResult::complete) writeLog(line, length);
      else atlasConsole().print(line);
    }
  }
  if (frame.result != shell::FrameResult::complete) return;
  if (bootHomeUs == 0 && frame.page == shell::Page::home) {
    const auto observedUs = esp_timer_get_time();
    bootHomeUs = observedUs - elapsed32(static_cast<uint32_t>(observedUs), frame.finishedUs);
  }
#ifndef ATLAS_DISABLE_CRASH_DIAGNOSTICS
  if (kStructuredLogging) {
    crashLastRender.page = static_cast<uint32_t>(frame.page);
    crashLastRender.selection = static_cast<uint32_t>(frame.selection);
    crashLastRender.heapLowBytes = heap_caps_get_minimum_free_size(kInternalHeap);
    crashLastRender.uptimeMs = static_cast<uint32_t>(clockNowMs());
  }
#endif
  recordTiming(frame.full ? Timing::fullFrame : Timing::partialFrame,
               frame.startedUs, frame.finishedUs);
  if (frame.request.hasInput) {
    recordTiming(Timing::inputFrame, frame.request.inputUs, frame.finishedUs);
  }
}

void reportMetrics() {
  if (!kStructuredLogging) return;
  const uint32_t now = millis();
#ifdef ATLAS_METRICS_PERIODIC
  if (reportLine == kMetricsLines && elapsed32(now, reportAtMs) >= 4000) reportLine = 0;
#endif
  if (reportLine == kMetricsLines || elapsed32(now, lastReportLineMs) < 50) return;
  if (reportLine == 0 && !bootFrameResolved) return;
  lastReportLineMs = now;
  const auto uptimeMs = static_cast<unsigned long long>(clockNowMs());
  char line[220];
  int length;
  if (reportLine == 0) {
    length = std::snprintf(line, sizeof(line),
        "perf t_ms=%llu metric=boot home_us=%llu reset=%d wake=%d wakes=%u app_bytes=%lu slot_bytes=%lu\n",
        uptimeMs, static_cast<unsigned long long>(bootHomeUs),
        resetReasonCode, wakeCauseCode, wakeCount,
        static_cast<unsigned long>(appBytes), static_cast<unsigned long>(appSlotBytes));
  } else if (reportLine == 1) {
    const auto startUs = metricsTime();
    multi_heap_info_t internal{};
    multi_heap_info_t external{};
    heap_caps_get_info(&internal, kInternalHeap);
    heap_caps_get_info(&external, kExternalHeap);
    const auto stackBytes = static_cast<unsigned long>(uxTaskGetStackHighWaterMark(nullptr));
    const auto collectionUs = elapsed32(metricsTime(), startUs);
    diagnostics::MemorySample sample;
    sample.known = true;
    sample.freeBytes = internal.total_free_bytes;
    sample.minimumBytes = internal.minimum_free_bytes;
    sample.largestBytes = internal.largest_free_block;
    sample.externalFreeBytes = external.total_free_bytes;
    sample.externalTotalBytes = external.total_free_bytes + external.total_allocated_bytes;
    sample.stackMinimumBytes = stackBytes;
    sample.collectionUs = collectionUs;
    length = diagnostics::formatMemory(line, sizeof(line), uptimeMs, sample);
  } else if (reportLine == 2) {
    const auto& capacity = state.statistics.nvs;
    length = std::snprintf(line, sizeof(line),
        "perf t_ms=%llu metric=nvs state=%s free=%zu total=%zu log_drops=%lu\n",
        uptimeMs, capacity.totalEntries ? "sampled" : "unavailable",
        capacity.freeEntries, capacity.totalEntries, static_cast<unsigned long>(logEvents.dropped()));
  } else {
    const size_t index = reportLine - 3;
    length = diagnostics::formatTiming(line, sizeof(line), uptimeMs,
                                       static_cast<Timing>(index), timings[index]);
  }
  if (length > 0 && static_cast<size_t>(length) < sizeof(line) &&
      writeLog(line, static_cast<size_t>(length))) {
    ++reportLine;
    if (reportLine == kMetricsLines) reportAtMs = now;
  }
}
