#include "sms_service.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
bool startsWith(const char* line, const char* prefix) {
  return std::strncmp(line, prefix, std::strlen(prefix)) == 0;
}

bool expired(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}
}

namespace messages {
bool SmsService::setPeer(const char* address, const char* national) {
  if (active() || sendResult_ == SendResult::pending ||
      !validRecipient(address) || address[0] != '+') {
    return false;
  }
  if (national != nullptr) {
    if (!validRecipient(national) || national[0] == '+') return false;
    const size_t length = std::strlen(national);
    const size_t fullLength = std::strlen(address);
    if (length >= fullLength || std::strcmp(address + fullLength - length, national) != 0) {
      return false;
    }
    std::strcpy(nationalPeer_, national);
  } else {
    nationalPeer_[0] = '\0';
  }
  std::strcpy(peer_, address);
  pendingCount_ = 0;
  restoreResult_ = 0;
  return true;
}

bool SmsService::requestSend(const char* recipient, const char* text) {
  if (!ready() || sendResult_ == SendResult::pending || recipient == nullptr ||
      (!inboxEnabled_ && (peer_[0] == '\0' || std::strcmp(peer_, recipient) != 0)) ||
      !encodeSubmit(recipient, text, submit_)) {
    return false;
  }
  Message message;
  message.direction = Direction::outgoing;
  // A reset while sending must never cause automatic retransmission.
  message.status = Status::uncertain;
  std::strcpy(message.address, recipient);
  std::strcpy(message.body, text);
  ChangeResult stored;
  if (records_) {
    stored = records_->prepare(message, sendId_);
  } else {
    sendId_ = static_cast<uint32_t>(history_->count);
    stored = append(*history_, message, key_);
  }
  if (stored != ChangeResult::saved) {
    sendResult_ = SendResult::storeError;
    return false;
  }
  sendResult_ = SendResult::pending;
  return true;
}

void SmsService::finishSend(SendResult result) {
  Status status = Status::uncertain;
  if (result == SendResult::sent) status = Status::sent;
  if (result == SendResult::failed) status = Status::failed;
  const auto stored = records_ ? records_->resolve(sendId_, status)
                               : setOutgoingStatus(*history_, sendId_, status, key_);
  sendResult_ = stored == ChangeResult::saved ? result : SendResult::storeError;
  step_ = Step::idle;
}

void SmsService::checkInbox(uint64_t since, uint32_t now) {
  if (since == 0) return;
  inboxSince_ = since;
  inboxAt_ = now;
  checkInbox_ = true;
}

void SmsService::modemStopped() {
  if (sendResult_ == SendResult::pending) {
    finishSend(step_ == Step::sending ? SendResult::uncertain : SendResult::failed);
  }
  configured_ = false;
  registered_ = false;
  if (step_ == Step::read) queue(reading_);
  // An unfinished restore is superseded by the restart, and a finished one
  // must not keep blocking later sessions.
  restoreResult_ = 0;
  settingsDirty_ = false;
  step_ = Step::idle;
}

void SmsService::command(Step step, const char* command, uint32_t now, uint32_t limit) {
  step_ = step;
  deadline_ = now + limit;
  transport_.command(command);
}

void SmsService::recover(uint32_t now) {
  modemStopped();
  configureAfter_ = now + 3000;
  transport_.restart();
}

void SmsService::configure(uint32_t now) {
  settingsDirty_ = true;
  if (scanMemoryChanged_ || std::strcmp(originalStorage_, receiveStorage_) != 0) {
    char text[24];
    std::snprintf(text, sizeof(text), "AT+CPMS=\"%s\"", receiveStorage_);
    command(Step::memory, text, now);
  } else {
    configureFormat(now);
  }
}

void SmsService::configureFormat(uint32_t now) {
  command(Step::format, "AT+CMGF=0", now);
}

void SmsService::restoreSettings() {
  restoreResult_ = settingsDirty_ || active() ? 1 : 2;
}

void SmsService::restoreFormat(uint32_t now) {
  command(Step::restoreFormat, originalFormat_ == 0 ? "AT+CMGF=0" : "AT+CMGF=1", now);
}

void SmsService::finishRestore(int result) {
  restoreResult_ = result;
  configured_ = false;
  if (result == 2) {
    settingsDirty_ = false;
    // A completed restore returns the modem to its saved configuration, so
    // the captured originals no longer describe a session this service
    // modified. Drop them; otherwise a later restore attempt would try to
    // write them back and poll() would stay blocked on a restore that can
    // never finish, leaving the service inert.
    originalStorage_[0] = '\0';
    receiveStorage_[0] = '\0';
    originalIndications_[0] = '\0';
    originalFormat_ = -1;
    settingsCaptured_ = false;
  }
  step_ = Step::idle;
}

void SmsService::poll(uint32_t now, bool available, bool registered) {
  if (registered && !registered_ && (inboxEnabled_ || inboxSince_ != 0)) {
    // Any re-registration, including after a sleep restart or a modem
    // recovery, re-arms the inbox scan so messages received while the
    // device was unattended are reconciled. Duplicate delivery identities
    // are rejected when the scan saves them.
    checkInbox_ = true;
    inboxAt_ = now + 12000;
  }
  registered_ = registered;
  if (active()) {
    if (expired(now, deadline_)) {
      if (step_ == Step::restoreFormat || step_ == Step::restoreMemory ||
          step_ == Step::restoreIndications) finishRestore(-1);
      recover(now);
    }
    return;
  }
  if (!available) return;
  if (restoreResult_ == 1 && sendResult_ != SendResult::pending) {
    if (!settingsDirty_) {
      finishRestore(2);
    } else {
      command(Step::restoreIndications, originalIndications_, now, 9000);
    }
  } else if (restoreResult_ == 2 || restoreResult_ == -1) {
    return;
  } else if (!configured_) {
    if (configureAfter_ == 0 || expired(now, configureAfter_)) {
      if (settingsCaptured_) {
        configure(now);
      } else {
        originalStorage_[0] = '\0';
        command(Step::getMemory, "AT+CPMS?", now);
      }
    }
  } else if (sendResult_ == SendResult::pending) {
    if (!registered_) {
      finishSend(SendResult::failed);
      return;
    }
    char text[32];
    std::snprintf(text, sizeof(text), "AT+CMGS=%u", static_cast<unsigned>(submit_.tpduLength));
    accepted_ = false;
    command(Step::prompt, text, now, 5000);
  } else if (pendingCount_ > 0 && (inboxEnabled_ || peer_[0] != '\0')) {
    reading_ = pending_[0];
    for (size_t i = 1; i < pendingCount_; ++i) pending_[i - 1] = pending_[i];
    --pendingCount_;
    hasDelivery_ = false;
    deliveryLength_ = 0;
    char text[32];
    std::snprintf(text, sizeof(text), "AT+CMGR=%u", reading_);
    command(Step::read, text, now, 9000);
  } else if (checkInbox_ && registered_ && expired(now, inboxAt_)) {
    checkInbox_ = false;
    inboxRecords_ = 0;
    deliveryLength_ = 0;
    command(Step::scan, "AT+CMGL=4", now, 10000);
  }
}

void SmsService::queue(unsigned index) {
  if (index == 0 || index > 65535 || pendingCount_ == sizeof(pending_) / sizeof(pending_[0])) {
    return;
  }
  for (size_t i = 0; i < pendingCount_; ++i) {
    if (pending_[i] == index) return;
  }
  pending_[pendingCount_++] = index;
}

void SmsService::receiveIndication(const char* line) {
  const char* storage = std::strchr(line, '"');
  if (storage == nullptr || receiveStorage_[0] == '\0' ||
      std::strncmp(storage + 1, receiveStorage_, 2) != 0 ||
      std::strncmp(storage + 3, "\",", 2) != 0) return;
  const char* number = storage + 5;
  char* end = nullptr;
  const unsigned long index = std::strtoul(number, &end, 10);
  if (end != number && *end == '\0' && index <= 65535) queue(static_cast<unsigned>(index));
}

void SmsService::acceptDelivery(bool fromInbox) {
  if (!hasDelivery_ || (fromInbox && delivery_.unixSeconds < inboxSince_)) return;
  ++decoded_;
  const bool same = std::strcmp(peer_, delivery_.address) == 0;
  const bool national = nationalPeer_[0] != '\0' &&
                        std::strcmp(nationalPeer_, delivery_.address) == 0;
  if (!inboxEnabled_ && !same && !national) {
    ++unmatched_;
    return;
  }
  if (records_) {
    bool duplicate = false;
    receiveResult_ = records_->receive(delivery_, duplicate);
    if (receiveResult_ == ChangeResult::saved) {
      if (duplicate) ++duplicates_;
      else ++received_;
    }
    return;
  }
  for (size_t i = 0; i < history_->count; ++i) {
    if (history_->entries[i].deliveryId == delivery_.deliveryId) {
      ++duplicates_;
      return;
    }
  }
  receiveResult_ = append(*history_, delivery_, key_);
  if (receiveResult_ == ChangeResult::saved) ++received_;
}

void SmsService::line(const char* line, uint32_t now) {
  if (startsWith(line, "+CMTI:")) {
    if (inboxEnabled_ || peer_[0] != '\0') {
      ++notifications_;
      receiveIndication(line);
    }
    return;
  }
  if (!active()) return;
  if (step_ == Step::getMemory && startsWith(line, "+CPMS:")) {
    char one[3]{}, two[3]{}, three[3]{};
    const auto supported = [](const char* name) {
      return std::strcmp(name, "ME") == 0 || std::strcmp(name, "SM") == 0;
    };
    if (std::sscanf(line, "+CPMS: \"%2[A-Z]\",%*u,%*u, \"%2[A-Z]\",%*u,%*u, \"%2[A-Z]\",%*u,%*u",
                    one, two, three) == 3 && supported(one) && supported(three)) {
      std::strcpy(originalStorage_, one);
      std::strcpy(receiveStorage_, three);
    }
    return;
  }
  if (step_ == Step::getFormat && startsWith(line, "+CMGF:")) {
    std::sscanf(line, "+CMGF: %d", &originalFormat_);
    return;
  }
  if (step_ == Step::getIndications && startsWith(line, "+CNMI:")) {
    unsigned mode, mt, bm, ds, bfr;
    if (std::sscanf(line, "+CNMI: %u,%u,%u,%u,%u", &mode, &mt, &bm, &ds, &bfr) == 5 &&
        mode <= 3 && mt <= 3 && bm <= 3 && ds <= 2 && bfr <= 1) {
      std::snprintf(originalIndications_, sizeof(originalIndications_),
                    "AT+CNMI=%u,%u,%u,%u,%u", mode, mt, bm, ds, bfr);
    }
    return;
  }
  const bool scanning = step_ == Step::scan || step_ == Step::scanOther;
  if ((step_ == Step::read && startsWith(line, "+CMGR:")) ||
      (scanning && startsWith(line, "+CMGL:"))) {
    if (scanning) ++inboxRecords_;
    const char* comma = std::strrchr(line, ',');
    deliveryLength_ = comma != nullptr ? std::strtoul(comma + 1, nullptr, 10) : 0;
    return;
  }
  if (step_ == Step::sending && startsWith(line, "+CMGS:")) {
    unsigned reference = 0;
    accepted_ = std::sscanf(line, "+CMGS: %u", &reference) == 1 && reference <= 255;
    return;
  }
  const bool ok = std::strcmp(line, "OK") == 0;
  const bool error = std::strcmp(line, "ERROR") == 0 ||
                     startsWith(line, "+CMS ERROR:") || startsWith(line, "+CME ERROR:");
  if (!ok && !error) {
    if ((step_ == Step::read || scanning) && deliveryLength_ != 0 && line[0] != '+') {
      hasDelivery_ = decodeDelivery(line, deliveryLength_, delivery_);
      deliveryLength_ = 0;
      if (scanning) acceptDelivery(true);
    }
    return;
  }
  if (step_ == Step::sending || step_ == Step::prompt) {
    const SendResult result = ok && accepted_ ? SendResult::sent
                             : error && !accepted_ ? SendResult::failed : SendResult::uncertain;
    finishSend(result);
    return;
  }
  if (step_ == Step::restoreIndications || step_ == Step::restoreFormat ||
      step_ == Step::restoreMemory) {
    if (!ok) {
      finishRestore(-1);
    } else if (step_ == Step::restoreIndications) {
      restoreFormat(now);
    } else if (step_ == Step::restoreFormat && std::strcmp(originalStorage_, receiveStorage_) != 0) {
      char text[24];
      std::snprintf(text, sizeof(text), "AT+CPMS=\"%s\"", originalStorage_);
      command(Step::restoreMemory, text, now);
    } else {
      finishRestore(2);
    }
    return;
  }
  if (step_ == Step::scan && scanBothStores_) {
    scanMemoryChanged_ = true;
    command(Step::scanSelect, receiveStorage_[0] == 'S' ? "AT+CPMS=\"ME\"" :
                                                        "AT+CPMS=\"SM\"", now, 9000);
  } else if (step_ == Step::scanSelect && ok) {
    deliveryLength_ = 0;
    command(Step::scanOther, "AT+CMGL=4", now, 10000);
  } else if (step_ == Step::scanSelect || step_ == Step::scanOther) {
    char text[24];
    std::snprintf(text, sizeof(text), "AT+CPMS=\"%s\"", receiveStorage_);
    command(Step::scanRestore, text, now, 9000);
  } else if (step_ == Step::scanRestore) {
    if (!ok) {
      recover(now);
      return;
    }
    scanMemoryChanged_ = false;
    ++inboxChecks_;
    step_ = Step::idle;
  } else if (ok && step_ == Step::getMemory && originalStorage_[0] != '\0') {
    originalFormat_ = -1;
    command(Step::getFormat, "AT+CMGF?", now);
  } else if (ok && step_ == Step::getFormat && (originalFormat_ == 0 || originalFormat_ == 1)) {
    originalIndications_[0] = '\0';
    command(Step::getIndications, "AT+CNMI?", now);
  } else if (ok && step_ == Step::getIndications && originalIndications_[0] != '\0') {
    settingsCaptured_ = true;
    configure(now);
  } else if (ok && step_ == Step::memory) {
    scanMemoryChanged_ = false;
    configureFormat(now);
  } else if (ok && step_ == Step::format) {
    command(Step::indications, "AT+CNMI=2,1,0,0,0", now);
  } else {
    if (ok && step_ == Step::indications) configured_ = true;
    if (ok && step_ == Step::read) acceptDelivery();
    if (step_ == Step::scan) ++inboxChecks_;
    if (!configured_ && step_ != Step::read) configureAfter_ = now + 5000;
    step_ = Step::idle;
  }
}

void SmsService::prompt(uint32_t now) {
  if (step_ != Step::prompt) return;
  step_ = Step::sending;
  deadline_ = now + 45000;
  transport_.submit(submit_.hex);
}
}
