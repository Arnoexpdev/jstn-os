#pragma once

#include "../messages/sms_records.h"
#include "inbox.h"

namespace records {
class LittleFsSmsRecords final : public messages::SmsRecords {
 public:
  explicit LittleFsSmsRecords(MessageStore& store, Tombstones* tombstones = nullptr)
      : inbox_(store, tombstones) {}

  messages::ChangeResult prepare(const messages::Message& message, uint32_t& id) override {
    return convert(inbox_.prepareSend(message, id));
  }

  messages::ChangeResult resolve(uint32_t id, messages::Status outcome) override {
    // The stored intent is already uncertain. A timeout must leave it intact.
    if (outcome == messages::Status::uncertain) return messages::ChangeResult::saved;
    return convert(inbox_.resolveSend(id, outcome));
  }

  messages::ChangeResult receive(const messages::Message& message, bool& duplicate) override {
    uint32_t id = 0;
    return convert(inbox_.receive(message, id, duplicate));
  }

  // Delete a stored incoming message and retain its identity so a later
  // re-indication is not recreated as unread.
  messages::ChangeResult removeIncoming(uint32_t id) {
    return convert(inbox_.removeIncoming(id));
  }

  messages::ChangeResult markRead(uint32_t id) {
    return convert(inbox_.markRead(id));
  }

  messages::ChangeResult unreadCount(uint32_t& result) {
    return convert(inbox_.unreadCount(result));
  }

  messages::ChangeResult removeRecord(uint32_t id) {
    return convert(inbox_.removeRecord(id));
  }

 private:
  static messages::ChangeResult convert(Status status) {
    using messages::ChangeResult;
    switch (status) {
      case Status::ok: return ChangeResult::saved;
      case Status::invalid: return ChangeResult::invalid;
      case Status::full: return ChangeResult::full;
      case Status::missing: return ChangeResult::missing;
      default: return ChangeResult::writeFailed;
    }
  }

  Inbox inbox_;
};
}
