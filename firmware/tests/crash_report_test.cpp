#include <cassert>
#include <cstring>

#include "diagnostics/crash_report.h"

namespace {

using diagnostics::CrashRecovery;
using diagnostics::CrashReport;

size_t format(char (&line)[160], const CrashReport& report, uint64_t uptime = 123) {
  return diagnostics::formatCrashLine(line, sizeof(line), uptime, 4, 89, report);
}

}  // namespace

int main() {
  char line[160];
  CrashReport report;
  report.state = CrashRecovery::valid;
  report.runningElfKnown = true;
  report.elfMatchesRunningBuild = true;
  std::strcpy(report.elfSha256, "54dd89382aa8517a");
  report.dumpBytes = 40960;
  assert(format(line, report) > 0);
  assert(std::strcmp(line,
      "crash uptime_ms=123 reset=4 state=valid provenance=matched"
      " elf=54dd89382aa8517a dump_bytes=40960 read_us=89\n") == 0);

  report.elfMatchesRunningBuild = false;
  assert(format(line, report) > 0);
  assert(std::strstr(line, "provenance=mismatch elf=54dd89382aa8517a"));

  report.runningElfKnown = false;
  assert(format(line, report) > 0);
  assert(std::strstr(line, "provenance=none elf=54dd89382aa8517a"));

  report.elfSha256[0] = '\n';
  assert(format(line, report) > 0);
  assert(std::strstr(line, "state=corrupt provenance=none elf=unknown"));

  std::memset(report.elfSha256, '7', sizeof(report.elfSha256));
  assert(format(line, report) > 0);
  assert(std::strstr(line, "state=corrupt provenance=none elf=unknown"));

  const CrashRecovery states[] = {CrashRecovery::absent, CrashRecovery::corrupt,
                                   CrashRecovery::inaccessible, CrashRecovery::notRun};
  const char* labels[] = {"state=absent", "state=corrupt", "state=inaccessible",
                          "state=not_run"};
  for (size_t i = 0; i < sizeof(states) / sizeof(states[0]); ++i) {
    report.state = states[i];
    const size_t length = format(line, report);
    assert(length > 0 && line[length - 1] == '\n');
    assert(std::strstr(line, labels[i]));
    assert(std::strstr(line, "provenance=none elf=unknown"));
  }

  assert(diagnostics::formatCrashLine(nullptr, 160, 123, 4, 89, report) == 0);
  assert(diagnostics::formatCrashLine(line, 0, 123, 4, 89, report) == 0);
  assert(diagnostics::formatCrashLine(line, 8, 123, 4, 89, report) == 0);
  assert(format(line, report, uint64_t{1} << 40) > 0);
  assert(std::strstr(line, "uptime_ms=1099511627776"));
}
