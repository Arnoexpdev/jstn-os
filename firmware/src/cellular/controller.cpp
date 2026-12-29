#include "controller.h"

#include <cstring>
#include "transaction.h"
#include "modem_clock.h"
#include "reconnect.h"

namespace {
const cellular::ModemPort* port = nullptr;
cellular::Packet* packet = nullptr;
char response[2 * messages::maxPduBytes + 16];
messages::SmsService* sms = nullptr;
bool smsEnabled = false;
void (*networkTimeObserver)(const cellular::ModemClock&) = nullptr;
void (*voiceObserver)(cellular::VoiceObservation) = nullptr;
void (*voiceReset)() = nullptr;
bool voiceWatching = false;
bool voiceCommandError = false;
bool voiceQuery = false;
bool voiceWakeQuery = false;
bool voiceQuerySeen = false;
unsigned emptyVoiceQueries = 0;
uint32_t voiceDeadline = 0;
uint32_t nextVoiceQuery = 0;
cellular::PhoneAction voiceAction = cellular::PhoneAction::none;
bool restartRequested = false;
cellular::Reconnect reconnect;
const cellular::Snapshot retrySnapshot = [] {
  cellular::Snapshot value;
  value.modem = cellular::Modem::unavailable;
  return value;
}();
size_t length = 0;
cellular::Transaction transaction;
uint32_t overflowCount = 0;

void power(bool enabled) {
  if (enabled) {
    length = 0;
    transaction.reset();
    port->open();
  } else {
    voiceWatching = false;
    voiceWakeQuery = false;
    voiceAction = cellular::PhoneAction::none;
    if (voiceReset) voiceReset();
    if (packet) packet->fail();
    port->close();
  }
}

void send(cellular::Owner owner, const char* command) {
  if (!transaction.begin(owner, std::strncmp(command, "AT+CMGS=", 8) == 0)) {
    restartRequested = true;
    return;
  }
  port->write(command, '\r');
}

cellular::Session session({power, [](bool down) { port->key(down); },
                           [](const char* command) { send(cellular::Owner::session, command); }}, true);
}

namespace a7682e {
void attachPacket(cellular::Packet& socket) { packet = &socket; }
void bind(const cellular::ModemPort& io) { port = &io; }

void request(bool enabled) { reconnect.request(enabled); }

static void disable(uint32_t now) {
  if (transaction.owner() == cellular::Owner::data) return;
  if (sms != nullptr) {
    if (sms->active()) return;
    sms->modemStopped();
  }
  if (session.snapshot().modem != cellular::Modem::off) transaction.release();
  session.disable(now);
}

void suspendForSleep() {
  // The approved sleep contract powers the modem down for the sleep
  // interval. It stays in the stopped state; the normal loop powers it
  // back up after wake so the wake scan can reconcile messages.
  reconnect.request(false);
  disable(port->now());
}
bool stopped() { return session.stopped(); }
const cellular::Snapshot& snapshot() {
  return reconnect.waiting() ? retrySnapshot : session.snapshot();
}

messages::SmsTransport smsTransport() {
  return {[](const char* command) { send(cellular::Owner::sms, command); },
          [](const char* pdu) {
            port->write(pdu, 0x1a);
          }, []() { restartRequested = true; }};
}

static bool voiceWindow() {
  return session.serialWindow() && transaction.owner() == cellular::Owner::idle &&
         cellular::registered(session.snapshot().network) && (!sms || !sms->active());
}

bool standbyBusy() {
  return transaction.owner() != cellular::Owner::idle ||
         (sms && sms->active()) ||
         (packet && (packet->phase() == cellular::Packet::Phase::queued ||
                     packet->phase() == cellular::Packet::Phase::running)) ||
         (!session.stopped() && (!session.serialWindow() || port->available() != 0));
}

bool standbyReady() {
  // The timer keeps driving poll(), including retry deadlines and deferred
  // inbox scans. Network availability is not a prerequisite for idle time.
  if (!reconnect.wanted() || !smsEnabled || !sms || voiceWatching ||
      sms->sendResult() == messages::SendResult::pending || standbyBusy()) return false;
  if (session.stopped()) return reconnect.waiting();
  return !cellular::registered(session.snapshot().network) || sms->ready();
}

bool voiceCommand(cellular::PhoneAction action, const char* number, uint32_t now) {
  using cellular::PhoneAction;
  if (!voiceWindow() || action == PhoneAction::none) return false;
  char dial[cellular::phoneNumberCapacity + 4] = "ATD";
  const char* command = action == PhoneAction::answer ? "ATA" : "AT+CHUP";
  if (action == PhoneAction::dial) {
    if (!cellular::validPhoneNumber(number)) return false;
    size_t end = 3;
    for (const char* ch = number; *ch; ++ch) {
      if (*ch >= '0' && *ch <= '9') dial[end++] = *ch;
      else if (*ch == '+' && ch == number) dial[end++] = *ch;
      else if (*ch != ' ' && *ch != '-') return false;
    }
    dial[end++] = ';';
    dial[end] = '\0';
    command = dial;
  }
  voiceAction = action;
  voiceQuery = false;
  voiceDeadline = now + 10000;
  send(cellular::Owner::voice, command);
  return true;
}

void checkCallsAfterWake() { voiceWakeQuery = true; }

void watchVoice(bool active) {
  if (active != voiceWatching) {
    emptyVoiceQueries = 0;
    nextVoiceQuery = port->now() + 750;
  }
  voiceWatching = active;
}

bool takeVoiceCommandError() {
  const bool failed = voiceCommandError;
  voiceCommandError = false;
  return failed;
}

void attachVoice(void (*observe)(cellular::VoiceObservation), void (*reset)()) {
  voiceObserver = observe;
  voiceReset = reset;
}

void attachNetworkTime(void (*observe)(const cellular::ModemClock&)) { networkTimeObserver = observe; }

void attachSms(messages::SmsService& service) { sms = &service; }
void enableSms(bool enabled) { smsEnabled = enabled; }

void poll(uint32_t now) {
  if (!reconnect.wanted()) {
    if (!session.stopped() || session.snapshot().modem != cellular::Modem::off) disable(now);
  } else if (session.stopped() && reconnect.takeStart(now)) {
    session.enable(now);
  }
  for (unsigned i = 0; i < cellular::maxBytesPerPoll && !restartRequested && !session.stopped() && port->available(); ++i) {
    const char byte = static_cast<char>(port->read());
    if (byte == '>' && !length && packet && transaction.owner() == cellular::Owner::data && packet->prompt()) {
      if (packet->phase() == cellular::Packet::Phase::done) restartRequested = true;
      continue;
    }
    if (byte == '>' && !length && sms && sms->waitingForPrompt() &&
        transaction.acceptPrompt()) {
      sms->prompt(now);
      continue;
    }
    if (byte == '\r' || byte == '\n') {
      while (length && response[length - 1] == ' ') --length;
      if (!length) continue;
      response[length] = '\0';
      length = 0;
      const auto route = transaction.line(response);
      if (packet && packet->line(response, route == cellular::Route::data)) continue;
      if (route == cellular::Route::timeNotice && networkTimeObserver) {
        cellular::ModemClock reading{};
        if (session.snapshot().modem == cellular::Modem::ready &&
            cellular::decodeNetworkTime(response, reading)) networkTimeObserver(reading);
      } else if (route == cellular::Route::session) {
        session.line(response, now);
      } else if (sms && (route == cellular::Route::sms || route == cellular::Route::smsNotice)) {
        sms->line(response, now);
      } else if (route == cellular::Route::voice && voiceObserver) {
        const auto observation = cellular::classifyVoice(response);
        // Any call-list row, including one we cannot interpret, prevents
        // treating this response as an empty list.
        if (voiceQuery && transaction.owner() == cellular::Owner::voice &&
            std::strncmp(response, "+CLCC:", 6) == 0) voiceQuerySeen = true;
        voiceObserver(observation);
      } else if (route == cellular::Route::voiceReply &&
                 transaction.owner() == cellular::Owner::idle) {
        const bool ok = std::strcmp(response, "OK") == 0;
        if (!voiceQuery && !ok) voiceCommandError = true;
        using cellular::PhoneAction;
        using cellular::VoiceEvent;
        cellular::VoiceObservation observation;
        if (voiceQuery) {
          emptyVoiceQueries = ok && !voiceQuerySeen ? emptyVoiceQueries + 1 : 0;
        }
        // A command acknowledgement alone does not confirm release.
        if (ok && voiceQuery && emptyVoiceQueries >= 2) {
          observation.event = VoiceEvent::ended;
        } else if (!ok && !voiceQuery && voiceAction == PhoneAction::dial) {
          observation.event = VoiceEvent::noDialTone;
        }
        if (voiceObserver) voiceObserver(observation);
        voiceQuery = false;
        voiceAction = PhoneAction::none;
        nextVoiceQuery = now + 750;
      }
    } else if (length == sizeof(response) - 1) {
      ++overflowCount;
      port->overflow(overflowCount);
      restartRequested = true;
    } else if (length || byte != ' ') {
      response[length++] = byte;
    }
  }
  if (packet && packet->expired(now)) {
    // After OK the UART is free and only a socket event is overdue.
    if (transaction.owner() == cellular::Owner::data) restartRequested = true;
    packet->fail();
  }
  if (transaction.owner() == cellular::Owner::session && session.responseExpired(now)) {
    restartRequested = true;
  }
  if (transaction.owner() == cellular::Owner::voice &&
      static_cast<int32_t>(now - voiceDeadline) >= 0) restartRequested = true;
  if (!restartRequested &&
      (voiceWakeQuery || (voiceWatching && static_cast<int32_t>(now - nextVoiceQuery) >= 0)) &&
      voiceWindow()) {
    voiceWakeQuery = false;
    voiceQuery = true;
    voiceQuerySeen = false;
    voiceDeadline = now + 3000;
    send(cellular::Owner::voice, "AT+CLCC");
  }
  if (!restartRequested && transaction.owner() != cellular::Owner::voice &&
      transaction.owner() != cellular::Owner::data && (sms == nullptr || !sms->active())) {
    // Initial AT is the sole retry allowed on the same transport session.
    if (transaction.owner() == cellular::Owner::sms || session.probeRetryDue(now)) {
      transaction.release();
    }
    session.tick(now);
    if (session.serialWindow() || session.stopped()) transaction.release();
  }
  if (!restartRequested && sms && (smsEnabled || sms->active())) {
    const bool simReady = session.snapshot().sim == cellular::Sim::ready;
    const bool canUseUart = smsEnabled && transaction.owner() != cellular::Owner::voice &&
                            transaction.owner() != cellular::Owner::data &&
                            session.serialWindow() &&
                            (simReady || sms->restoreResult() == 1);
    sms->poll(now, canUseUart, cellular::registered(session.snapshot().network));
  }
  if (!restartRequested && packet && reconnect.wanted() && !voiceWatching && voiceWindow() &&
      !port->available() && packet->take(now)) send(cellular::Owner::data, packet->command);
  if (restartRequested) {
    if (packet) packet->fail();
    restartRequested = false;
    if (sms) sms->modemStopped();
    transaction.reset();
    length = 0;
    session.restart();
    reconnect.failed(now);
  }
  if (session.stopped() && session.snapshot().modem == cellular::Modem::unavailable) {
    reconnect.failed(now);
  } else if (cellular::registered(session.snapshot().network)) {
    reconnect.registered();
  }
}
}
