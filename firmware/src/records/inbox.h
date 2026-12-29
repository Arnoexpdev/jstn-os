#pragma once

#include "store.h"
#include "tombstones.h"

namespace records {
// Used under the record store's single owner. Only a nonzero modem delivery
// identity is eligible for deduplication; legacy zero means unknown.
//
// A deleted incoming identity is retained in the bounded tombstone set, so
// a later re-indication of the same message is dropped instead of being
// recreated as unread. Genuinely new identities are always accepted.
class Inbox {
 public:
  explicit Inbox(MessageStore& store, Tombstones* tombstones = nullptr)
      : store_(store), tombstones_(tombstones) {}

  Status receive(messages::Message message, uint32_t& id, bool& duplicate) {
    id = 0;
    duplicate = false;
    if (message.direction != messages::Direction::incoming ||
        !messages::validMessage(message)) return Status::invalid;
    if (message.deliveryId != 0) {
      if (tombstones_) {
        bool tombstoned = false;
        const auto checked = tombstones_->contains(message.deliveryId, tombstoned);
        if (checked != Status::ok) return checked;
        if (tombstoned) {
          duplicate = true;
          return Status::ok;
        }
      }
      uint32_t found = 0;
      const auto status = store_.visit([&](const Entry<messages::Message>& entry) {
        if (!found && entry.value.direction == messages::Direction::incoming &&
            entry.value.deliveryId == message.deliveryId) found = entry.id;
      });
      if (status != Status::ok && status != Status::missing) return status;
      if (found) {
        id = found;
        duplicate = true;
        return Status::ok;
      }
    }
    message.unread = true;
    return store_.add(message, id);
  }

  // Delete a stored incoming message and retain its identity so a later
  // re-indication is not recreated. Outgoing records and unknown
  // identities carry no tombstone.
  Status removeIncoming(uint32_t id) {
    if (!id) return Status::invalid;
    Page<messages::Message> page;
    const auto status = store_.page(id - 1, 1, page);
    if (status != Status::ok) return status;
    if (!page.count || page.entries[0].id != id) return Status::missing;
    const auto& message = page.entries[0].value;
    if (message.direction != messages::Direction::incoming) return Status::invalid;
    if (tombstones_ && message.deliveryId != 0) {
      const auto retained = tombstones_->add(message.deliveryId);
      if (retained != Status::ok) return retained;
    }
    return store_.remove(id);
  }

  // Persist uncertainty before handing a message to a modem. Reopening
  // this store only exposes history; it does not schedule transmission.
  Status prepareSend(messages::Message message, uint32_t& id) {
    if (message.direction != messages::Direction::outgoing) return Status::invalid;
    message.status = messages::Status::uncertain;
    message.unread = false;
    return store_.add(message, id);
  }

  Status resolveSend(uint32_t id, messages::Status outcome) {
    if (!id || (outcome != messages::Status::sent && outcome != messages::Status::failed)) {
      return Status::invalid;
    }
    Page<messages::Message> page;
    const auto status = store_.page(id - 1, 1, page);
    if (status != Status::ok) return status;
    if (!page.count || page.entries[0].id != id) return Status::missing;
    auto& message = page.entries[0].value;
    if (message.direction != messages::Direction::outgoing) return Status::invalid;
    if (message.status == outcome) return Status::ok;
    if (message.status != messages::Status::uncertain) return Status::conflict;
    message.status = outcome;
    return store_.update(id, message);
  }

  Status markRead(uint32_t id) {
    if (!id) return Status::invalid;
    Page<messages::Message> page;
    const auto status = store_.page(id - 1, 1, page);
    if (status != Status::ok) return status;
    if (!page.count || page.entries[0].id != id) return Status::missing;
    auto& message = page.entries[0].value;
    if (!message.unread) return Status::ok;
    message.unread = false;
    return store_.update(id, message);
  }

  Status unreadCount(uint32_t& result) {
    uint32_t count = 0;
    auto status = store_.visit([&](const Entry<messages::Message>& entry) {
      if (entry.value.unread) ++count;
    });
    if (status == Status::missing) status = Status::ok;
    if (status == Status::ok) result = count;
    return status;
  }

  Status removeRecord(uint32_t id) {
    return store_.remove(id);
  }

 private:
  MessageStore& store_;
  Tombstones* tombstones_;
};
}
