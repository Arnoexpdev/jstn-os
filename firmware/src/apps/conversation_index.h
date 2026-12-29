#pragma once
#include "../shell/shell.h"
#include <cstring>

namespace apps {
// Slot numbers are stable during a scan. Keep addresses once per conversation,
// and record IDs in append order. The renderer only receives a small window.
template<size_t Limit>
class ConversationIndex {
  static_assert(Limit <= 256, "SMS index uses byte slots");
  struct Peer {
    char address[messages::addressCapacity];
    uint16_t count, unread, last, firstUnread;
  };
  Peer peers[Limit];
  uint8_t owners[Limit], order[Limit];
  uint32_t ids[Limit];
  size_t used = 0, total = 0, unread = 0;

  size_t find(const char* address) const {
    for (size_t i = 0; i < used; ++i)
      if (!std::strcmp(peers[i].address, address)) return i;
    return used;
  }
  size_t rank(size_t slot) const {
    for (size_t i = 0; i < used; ++i) if (order[i] == slot) return i;
    return used;
  }

 public:
  void clear() { used = total = unread = 0; }
  bool add(uint32_t id, const messages::Message& message) {
    if (total == Limit) return false;
    const size_t slot = find(message.address);
    Peer& peer = peers[slot];
    if (slot == used) {
      ++used;
      std::strcpy(peer.address, message.address);
      peer.count = peer.unread = 0;
      peer.firstUnread = shell::noUnread;
    }
    if (message.unread && message.direction == messages::Direction::incoming) {
      if (!peer.unread) peer.firstUnread = peer.count;
      ++peer.unread;
      ++unread;
    }
    ++peer.count;
    peer.last = total;
    ids[total] = id;
    owners[total++] = slot;
    return true;
  }
  void finish() {
    size_t row = 0;
    for (size_t i = total; i > 0; --i) {
      const auto slot = owners[i - 1];
      if (peers[slot].last == i - 1) order[row++] = slot;
    }
  }

  // Return record offsets for a single inbox or thread window.
  void project(shell::State& s, uint8_t* offsets) const {
    using namespace shell;
    auto& v = s.sms;
    const auto request = v.request;
    v.request = SmsRequest::none;
    s.messageTotal = total;
    s.unreadCount = unread;
    s.historyResult = total ? messages::LoadResult::ready : messages::LoadResult::empty;
    v.conversations = used;
    if (s.page == Page::composeMessage) {
      const size_t slot = find(s.compose.recipient);
      if (s.compose.mode != ComposeMode::address && slot < used) {
        if (peers[slot].unread > v.unread) s.compose.newArrival = true;
        v.unread = peers[slot].unread;
      }
      return;
    }
    const bool list = s.page == Page::app && s.selection == messagesApp;
    const bool thread = s.page == Page::conversation || s.page == Page::messageDetail ||
                        s.page == Page::messageDelete;
    if (!list && !thread) {
      v.visible = 0;
      return;
    }

    if (thread) {
      const size_t slot = find(v.peer);
      if (slot < used) {
        const auto& peer = peers[slot];
        v.listIndex = rank(slot);
        const bool follow = s.page == Page::conversation && request == SmsRequest::none &&
                            v.position + 1 == v.count && peer.count > v.count;
        v.count = peer.count;
        v.unread = peer.unread;
        v.firstUnread = peer.firstUnread;
        if (request == SmsRequest::open || request == SmsRequest::firstUnread) {
          v.position = peer.unread ? peer.firstUnread : peer.count - 1;
          v.divider = peer.firstUnread;
          v.dividerCount = peer.unread;
        } else if (request == SmsRequest::latest || follow || v.position >= v.count) {
          v.position = v.count - 1;
          v.divider = peer.firstUnread;
          v.dividerCount = peer.unread;
        }
        if (request == SmsRequest::open || request == SmsRequest::firstUnread ||
            request == SmsRequest::latest || follow || !v.inWindow(v.position)) {
          v.first = v.position ? v.position - 1 : 0;
        }
        if (v.first + threadRows > v.count) v.first = v.count > threadRows ? v.count - threadRows : 0;
        v.visible = 0;
        size_t n = 0;
        for (size_t i = 0; i < total && v.visible < threadRows; ++i) {
          if (owners[i] == slot && n++ >= v.first) {
            offsets[v.visible] = i;
            v.ids[v.visible++] = ids[i];
          }
        }
        return;
      }
      if (request == SmsRequest::open) {
        // A new recipient does not create an empty conversation.
        s.compose = {};
        std::strcpy(s.compose.recipient, v.peer);
        s.compose.mode = ComposeMode::writing;
        s.compose.field = ComposeField::body;
        s.compose.focused = true;
        s.page = Page::composeMessage;
        v.unread = v.count = v.visible = 0;
        return;
      }
      if (v.fromContact) {
        v = {};
        s.page = Page::contactDetail;
        return;
      }
      s.page = Page::app;
    }
    if (request == SmsRequest::inbox) v.listIndex = 0;
    else if (request != SmsRequest::listMove && v.peer[0]) {
      const size_t current = rank(find(v.peer));
      if (current < used) v.listIndex = current;
    }
    if (v.listIndex >= used) v.listIndex = used ? used - 1 : 0;
    v.peer[0] = 0;
    if (used) std::strcpy(v.peer, peers[order[v.listIndex]].address);
    v.first = v.listIndex / messagesPerPage * messagesPerPage;
    v.visible = 0;
    v.count = v.unread = 0;
    for (size_t i = v.first; i < used && v.visible < messagesPerPage; ++i) {
      const auto& peer = peers[order[i]];
      offsets[v.visible] = peer.last;
      v.ids[v.visible] = ids[peer.last];
      v.badges[v.visible++] = peer.unread;
    }
  }
};
}
