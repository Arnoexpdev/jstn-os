#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../src/archive/archive.h"
#include "../src/cellular/bench_observation.h"
#include "../src/cellular/call_state.h"
#include "../src/cellular/phone_state.h"
#include "../src/cellular/wake_reconciliation.h"
#include "../src/diagnostics/export.h"

namespace {
using namespace cellular;
using records::Status;

struct Fault {
  unsigned calls = 0;
  unsigned stopAt = 0;
  bool interrupted() { return ++calls >= stopAt && stopAt != 0; }
};

class MemoryFiles final : public records::Files {
 public:
  explicit MemoryFiles(Fault& fault) : fault_(fault) {}
  std::map<std::string, std::vector<uint8_t>> files;
  bool present = true;
  bool readOnly = false;
  bool full = false;

  Status open(const char* name, bool writing, int& handle) override {
    if (fault_.interrupted()) return Status::io;
    if (!present) return Status::unavailable;
    if (writing && readOnly) return Status::readOnly;
    if (!writing && !files.count(name)) return Status::missing;
    if (writing) files[name].clear();
    assert(!active_);
    leaf_ = name;
    active_ = true;
    offset_ = 0;
    handle = 0;
    return Status::ok;
  }

  Status read(int, uint8_t* data, size_t size, size_t& received) override {
    if (fault_.interrupted()) return Status::io;
    const auto& file = files.at(leaf_);
    received = std::min(size, file.size() - offset_);
    if (received) std::memcpy(data, file.data() + offset_, received);
    offset_ += received;
    return Status::ok;
  }

  Status write(int, const uint8_t* data, size_t size) override {
    if (fault_.interrupted()) return Status::io;
    if (full) return Status::full;
    auto& file = files.at(leaf_);
    file.insert(file.end(), data, data + size);
    return Status::ok;
  }

  Status close(int, bool) override {
    active_ = false;
    return fault_.interrupted() ? Status::io : Status::ok;
  }

  void discard(const char* path) override {
    if (!fault_.interrupted()) files.erase(path);
  }

  Status publish(const char* staged, const char* committed) override {
    if (fault_.interrupted()) return Status::io;
    assert(!active_);
    files[committed] = files.at(staged);
    files.erase(staged);
    return Status::ok;
  }

 private:
  Fault& fault_;
  std::string leaf_;
  size_t offset_ = 0;
  bool active_ = false;
};

class MemorySource final : public archive::Source {
 public:
  explicit MemorySource(Fault& fault) : fault_(fault) {}
  bool reclaimed = false;
  uint8_t changed = 0;
  unsigned retireCalls = 0;

  Status item(const archive::Batch&, uint32_t index, archive::Item& output) override {
    if (fault_.interrupted()) return Status::io;
    if (reclaimed) return Status::missing;
    output.id = 1 + index * 2;
    output.size = 2;
    output.bytes[0] = static_cast<uint8_t>(index);
    output.bytes[1] = changed;
    return Status::ok;
  }

  Status retired(const archive::Batch&, bool& result) override {
    if (fault_.interrupted()) return Status::io;
    result = reclaimed;
    return Status::ok;
  }

  Status retire(const archive::Batch&) override {
    if (fault_.interrupted()) return Status::io;
    ++retireCalls;
    reclaimed = true;
    return Status::ok;
  }

 private:
  Fault& fault_;
};

archive::Batch batch() {
  archive::Batch value;
  value.id = 1;
  value.media = 17;
  value.count = 6;
  return value;
}

void mediumFailures() {
  Fault fault;
  MemoryFiles internal(fault), card(fault);
  MemorySource source(fault);
  archive::Archive archive(internal, card, source);
  const auto b = batch();
  assert(archive.copy(b, 0) == Status::unavailable);
  assert(archive.copy(b, 18) == Status::conflict);
  card.present = false;
  assert(archive.copy(b, 17) == Status::unavailable);
  assert(!source.reclaimed);
  card.present = true;
  card.readOnly = true;
  assert(archive.copy(b, 17) == Status::readOnly);
  card.readOnly = false;
  card.full = true;
  assert(archive.copy(b, 17) == Status::full);
  card.full = false;
  assert(archive.copy(b, 17) == Status::ok);
  assert(archive.copy(b, 17) == Status::ok);
  assert(card.files.size() == 1 && !source.reclaimed);
  archive::Page page;
  assert(archive.page(b, 17, 0, page) == Status::ok && page.count == 4 && page.more && page.next == 7);
  assert(archive.page(b, 17, page.next, page) == Status::ok && page.count == 2 && !page.more);
  assert(page.items[0].id == 9 && page.items[1].id == 11);
  source.changed = 1;
  assert(archive.reclaim(b, 17) == Status::conflict);
  source.changed = 0;
  card.files.begin()->second.back() ^= 1;
  assert(archive.page(b, 17, 0, page) == Status::corrupt && page.count == 0);
  assert(archive.reclaim(b, 17) == Status::corrupt && !source.reclaimed);
  card.files.begin()->second.back() ^= 1;
  internal.files.at("archive.jrn").back() ^= 1;
  assert(archive.reclaim(b, 17) == Status::corrupt && !source.reclaimed);
  internal.files.at("archive.jrn").back() ^= 1;
  assert(archive.reclaim(b, 18) == Status::conflict);
  assert(archive.reclaim(b, 17) == Status::ok);
  assert(archive.reclaim(b, 17) == Status::ok && source.retireCalls == 1);
}

void interruptedTransfers() {
  const auto b = batch();
  Fault baseline;
  MemoryFiles internalImage(baseline), cardImage(baseline);
  MemorySource origin(baseline);
  archive::Archive good(internalImage, cardImage, origin);
  assert(good.copy(b, 17) == Status::ok);
  const unsigned copySteps = baseline.calls;
  baseline.calls = 0;
  assert(good.reclaim(b, 17) == Status::ok);
  const unsigned reclaimSteps = baseline.calls;
  for (unsigned cut = 1; cut <= copySteps; ++cut) {
    Fault fault;
    fault.stopAt = cut;
    MemoryFiles internal(fault), card(fault);
    MemorySource source(fault);
    archive::Archive recover(internal, card, source);
    recover.copy(b, 17);
    assert(!source.reclaimed);
    fault.stopAt = 0;
    assert(recover.copy(b, 17) == Status::ok);
    assert(card.files.size() == 1 && !source.reclaimed);
  }
  for (unsigned cut = 1; cut <= reclaimSteps; ++cut) {
    Fault fault;
    MemoryFiles internal(fault), card(fault);
    MemorySource source(fault);
    archive::Archive recover(internal, card, source);
    assert(recover.copy(b, 17) == Status::ok);
    fault.calls = 0;
    fault.stopAt = cut;
    recover.reclaim(b, 17);
    fault.stopAt = 0;
    assert(recover.reclaim(b, 17) == Status::ok);
    assert(source.reclaimed && source.retireCalls == 1);
  }
  std::printf("archive interruption points: %u copy, %u reclaim\n", copySteps, reclaimSteps);
}

void exportBoundaries() {
  Fault fault;
  MemoryFiles card(fault);
  diagnostics::ExportSummary summary;
  summary.resetCode = 42;
  summary.heapLow = UINT32_MAX;
  card.present = false;
  assert(diagnostics::exportSummary(card, 0, summary) == Status::unavailable);
  card.present = true;
  card.readOnly = true;
  assert(diagnostics::exportSummary(card, 0, summary) == Status::readOnly);
  card.readOnly = false;
  card.full = true;
  assert(diagnostics::exportSummary(card, 0, summary) == Status::full && card.files.empty());
  card.full = false;
  assert(diagnostics::exportSummary(card, 4, summary) == Status::invalid);
  for (uint8_t slot = 0; slot < 4; ++slot) {
    assert(diagnostics::exportSummary(card, slot, summary) == Status::ok);
    assert(diagnostics::verifyExport(card, slot) == Status::ok);
  }
  assert(card.files.size() == 4);
  for (const auto& file : card.files) {
    const std::string raw(file.second.begin(), file.second.end());
    assert(raw.size() < diagnostics::exportMaxBytes);
    assert(raw.find("reset=42\n") != std::string::npos);
    assert(raw.find("heap_low_bytes=4294967295\n") != std::string::npos);
    assert(raw.find("test-secret") == std::string::npos);
    assert(raw.find("+12025550123") == std::string::npos);
  }
  const auto snapshot = card.files;
  card.files["diag-0.txt"].pop_back();
  assert(diagnostics::verifyExport(card, 0) == Status::corrupt);
  card.files["diag-0.txt"] = snapshot.at("diag-0.txt");
  card.files["diag-0.txt"].push_back('x');
  assert(diagnostics::verifyExport(card, 0) == Status::corrupt);
  card.files = snapshot;
  fault.calls = 0;
  fault.stopAt = 3;
  summary.resetCode = 43;
  assert(diagnostics::exportSummary(card, 0, summary) == Status::io);
  fault.stopAt = 0;
  assert(card.files.at("diag-0.txt") == snapshot.at("diag-0.txt"));
  assert(diagnostics::exportSummary(card, 0, summary) == Status::ok);
  assert(card.files.size() == 4);
}

void phoneAndWakeReplay() {
  PhoneState phone;
  assert(!validPhoneNumber(""));
  assert(!validPhoneNumber("callme"));
  assert(validPhoneNumber("+1 202 555 0123"));
  std::strcpy(phone.draft().number, "+12025550123");
  assert(phone.request(PhoneAction::dial, 7));
  assert(phone.take(8) == PhoneAction::none);
  assert(phone.take(7) == PhoneAction::none);
  assert(phone.request(PhoneAction::dial, 7));
  assert(phone.take(7) == PhoneAction::dial);
  assert(phone.take(7) == PhoneAction::none);

  phone.interrupt(8);
  assert(!phone.resume(7));
  assert(phone.resume(8));
  phone.setRing();
  assert(phone.overlay() == PhoneOverlay::ringing);
  assert(phone.request(PhoneAction::answer, 8));
  assert(phone.take(8) == PhoneAction::answer);
  phone.setActive();
  assert(phone.overlay() == PhoneOverlay::active);
  phone.setEnded(true);
  assert(phone.overlay() == PhoneOverlay::missed);
  assert(phone.missed() == 1);
  phone.clearMissed();
  assert(phone.missed() == 0);

  WakeReconState wake;
  assert(reconcileWake(wake, 1, 0, 1) == ReconcileResult::resleepBlocked);
  assert(reconcileWake(wake, 1, 0, 1) == ReconcileResult::idle);
  assert(permitResleep(wake));
  assert(reconcileWake(wake, 2, 0, 2) == ReconcileResult::resleepBlocked);
  assert(!permitResleep(wake));
  wake.callActive = true;
  assert(!permitResleep(wake));
  wake.callActive = false;
  wake.userInput = true;
  assert(!permitResleep(wake));
  wake.userInput = false;
  wake.storageBusy = true;
  assert(reconcileWake(wake, 2, 0, 3) == ReconcileResult::inboxPending);
  assert(!permitResleep(wake));
  wake.storageBusy = false;
  wake.storageError = true;
  assert(reconcileWake(wake, 2, 0, 3) == ReconcileResult::storageError);
  assert(!permitResleep(wake));
}

void standbyPollIntervals() {
  using cellular::StandbyPollSchedule;
  StandbyPollSchedule schedule;
  const uint32_t start = UINT32_MAX - 500;
  schedule.start(start);
  assert(schedule.callDue(start));
  assert(!schedule.callDue(start));
  assert(!schedule.callDue(start + StandbyPollSchedule::callIntervalMs - 1));
  assert(schedule.callDue(start + StandbyPollSchedule::callIntervalMs));
  assert(!schedule.inboxDue(start + StandbyPollSchedule::inboxIntervalMs - 1));
  const uint32_t nextInbox = start + StandbyPollSchedule::inboxIntervalMs;
  assert(schedule.inboxDue(nextInbox));
  assert(!schedule.inboxDue(nextInbox));
}

void wakeAndVoiceReplay() {
  using namespace cellular;
  WakeSample initial, later;
  assert(wakeActivity(initial, later) == 0);
  later.riActive = true;
  assert(wakeActivity(initial, later) == riActivity);
  later.riActive = false;
  later.riEdges = 2;
  assert(wakeActivity(initial, later) == riActivity);
  later.keypadEdges = 1;
  assert(wakeActivity(initial, later) == (riActivity | keypadActivity));
  initial = later;
  assert(wakeActivity(initial, later) == 0);
  initial.riEdges = UINT32_MAX;
  later.riEdges = 0;
  assert(wakeActivity(initial, later) == riActivity);

  assert(classifyVoice("RING").event == VoiceEvent::ring);
  assert(classifyVoice("+CRING: VOICE").event == VoiceEvent::ring);
  assert(classifyVoice("ERROR").event == VoiceEvent::ignored);
  assert(classifyVoice("OK").event == VoiceEvent::ignored);
  assert(classifyVoice("NO CARRIER").event == VoiceEvent::ended);
  assert(classifyVoice("BUSY").event == VoiceEvent::busy);
  assert(classifyVoice("NO ANSWER").event == VoiceEvent::noAnswer);
  assert(classifyVoice("+CLCC: 1,0,2,0,0").event == VoiceEvent::dialing);
  assert(classifyVoice("+CLCC: 1,0,3,0,0").event == VoiceEvent::alerting);
  assert(classifyVoice("+CLCC: 1,0,0,0,0").event == VoiceEvent::active);
  assert(classifyVoice("+CLCC: 2,1,4,0,0,\"+12025550123\",145").incoming);
  assert(classifyVoice("+CLCC: 2,1,5,0,0").event == VoiceEvent::waiting);
  assert(classifyVoice("+CLCC: 2,1,1,0,0").event == VoiceEvent::held);
  assert(classifyVoice("+CLCC: 1,0,0,1,0").event == VoiceEvent::ignored);
  assert(classifyVoice("+CLCC: 1,0,0").event == VoiceEvent::malformed);
  assert(classifyVoice("+CLCC: 256,0,0,0,0").event == VoiceEvent::malformed);
  const auto clip = classifyVoice("+CLIP: \"12025550142\",145,\"\",0,\"A, B\",0");
  assert(clip.event == VoiceEvent::callerId && clip.incoming && !clip.withheld);
  assert(!std::strcmp(clip.number, "+12025550142"));
  assert(!std::strcmp(classifyVoice("+CLCC: 1,1,4,0,0,\"00123\",129").number, "00123"));
  assert(!std::strcmp(classifyVoice("+CLCC: 1,1,0,0,0,\"+12025550123\",145,\"\",0,0").number,
                      "+12025550123"));
  const auto hidden = classifyVoice("+CLIP: \"12025550142\",145,,,\"Hidden\",1");
  assert(hidden.withheld && !hidden.number[0]);
  assert(classifyVoice("+CLCC: 1,1,4,0,0,\"\",128,\"\",0,1").withheld);
  assert(!classifyVoice("+CLIP: \"12025550142\",145,,,,2").number[0]);
  assert(!classifyVoice("+CLIP: \"12025550142\",145,,,\"untouched").number[0]);
  assert(!classifyVoice("+CLIP: \"12345678901234567890\",145").number[0]);
  assert(!classifyVoice("+CLIP: \"123456789012345678901\",129").number[0]);
  assert(!classifyVoice("+CLIP: \"12+345\",129").number[0]);
  assert(!classifyVoice("+CLIP: \"12345\",129garbage").number[0]);
  const auto badPeer = classifyVoice("+CLCC: 1,1,4,0,0,\"1234");
  assert(badPeer.event == VoiceEvent::incoming && !badPeer.number[0]);

  CallStateService incoming;
  assert(incoming.observe(classifyVoice("RING"), 100, "+12025550123"));
  assert(incoming.state() == CallState::ringing);
  assert(incoming.observe(classifyVoice("RING"), 100, "+12025550123"));
  assert(incoming.observe(classifyVoice("+CLCC: 1,1,4,0,0"), 110, "+12025550123"));
  assert(incoming.state() == CallState::ringing);
  assert(incoming.observe(classifyVoice("+CLCC: 1,1,0,0,0"), 120, "+12025550123"));
  assert(incoming.state() == CallState::active);
  assert(incoming.observe(classifyVoice("NO CARRIER"), 125, nullptr));
  assert(incoming.completeAvailable());
  assert(incoming.completed().direction == CallDirection::incoming);
  assert(incoming.completed().durationSeconds == 25);
  assert(incoming.completed().outcome == CallOutcome::completed);

  CallStateService missed;
  assert(missed.observe(classifyVoice("RING"), 200, nullptr));
  assert(missed.observe(classifyVoice("NO CARRIER"), 205, nullptr));
  assert(missed.completed().outcome == CallOutcome::missed);
  assert(missed.completed().address[0] == '\0');

  CallStateService failed;
  assert(failed.observe(classifyVoice("+CLCC: 1,0,2,0,0"), 300, nullptr));
  assert(failed.observe(classifyVoice("NO ANSWER"), 304, nullptr));
  assert(failed.completed().direction == CallDirection::outgoing);
  assert(failed.completed().outcome == CallOutcome::noAnswer);
  assert(failed.completed().durationSeconds == 4);

  uint8_t encoded[encodedCallSize];
  encodeCall(encoded, failed.completed());
  CallRecord decoded;
  assert(decodeCall(encoded, decoded));
  assert(decoded.direction == failed.completed().direction);
  assert(decoded.outcome == failed.completed().outcome);
  assert(decoded.durationSeconds == 4);
}
}

int main() {
  mediumFailures();
  interruptedTransfers();
  exportBoundaries();
  phoneAndWakeReplay();
  standbyPollIntervals();
  wakeAndVoiceReplay();
  assert(cellular::classifyVoice("VOICE CALL: END: 000017").event ==
         cellular::VoiceEvent::ended);
}
