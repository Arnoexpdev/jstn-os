#pragma once

#include "../shell/shell.h"
#include "../messages/sms_pdu.h"
#include <cstring>

namespace conversations {
using namespace shell;
constexpr int top = 76, inboxPitch = 46, rowSize = 45, footer = 277;
constexpr size_t bubbleColumns = 27;

inline bool inbox(const State& s) {
  return s.page == Page::app && s.selection == messagesApp;
}
inline bool active(const State& s) {
  return inbox(s) || s.page == Page::conversation || s.page == Page::messageDetail ||
         s.page == Page::messageDelete || s.page == Page::composeMessage;
}
inline const messages::Message& current(const State& s) {
  return messageAt(s, s.sms.position - s.sms.first);
}

inline int bubbleTop(const ConversationView& v, size_t row) {
  const bool marker = v.inWindow(v.divider) && v.divider <= v.first + row;
  return top + int(row) * 52 + (marker ? 19 : 0);
}

inline bool clipped(const char* body) {
  return std::strlen(body) > 2 * bubbleColumns || std::strchr(body, '\n') || std::strchr(body, '\r');
}

inline void request(State& s, SmsRequest action) {
  s.sms.request = action;
  s.messageFeedback = nullptr;
  if (!s.recordStore) refreshLegacy(s);
}

inline void open(State& s, const char* number, bool contact = false) {
  auto& v = s.sms;
  std::strcpy(v.peer, number);
  v.fromContact = contact;
  s.compose = {};
  s.page = Page::conversation;
  request(s, SmsRequest::open);
}

inline bool leaveThread(State& s) {
  if (s.sms.fromContact) {
    s.page = Page::contactDetail;
    s.sms = {};
  } else {
    s.page = Page::app;
    request(s, SmsRequest::returnToList);
  }
  return true;
}

inline bool closeDraft(State& s) {
  const bool reply = s.compose.reply;
  s.compose = {};
  if (!reply) return leaveThread(s);
  s.page = Page::conversation;
  request(s, SmsRequest::move);
  return true;
}

inline bool back(State& s) {
  auto& f = s.compose;
  if (s.page == Page::conversation) return leaveThread(s);
  if (s.page == Page::messageDelete) s.page = Page::messageDetail;
  else if (s.page == Page::messageDetail) s.page = Page::conversation;
  else if (s.page == Page::composeMessage) {
    if (f.sending || f.sendRequested) return false;
    if (f.mode == ComposeMode::discard || f.mode == ComposeMode::resend ||
        f.mode == ComposeMode::uncertain) {
      if (f.mode == ComposeMode::discard && f.field == ComposeField::body) f.focused = true;
      f.mode = ComposeMode::writing;
      f.confirm = false;
    } else if (f.body[0]) {
      f.focused = false;
      f.mode = ComposeMode::discard;
      f.confirm = false;
    } else return closeDraft(s);
  } else return false;
  return true;
}

inline bool selectRow(State& s, size_t index) {
  auto& v = s.sms;
  v.listIndex = index;
  if (!v.inWindow(index)) request(s, SmsRequest::listMove);
  else std::strcpy(v.peer, messageAt(s, index - v.first).address);
  return true;
}
inline bool openRow(State& s, size_t row) {
  if (row >= s.sms.visible) return false;
  s.sms.listIndex = s.sms.first + row;
  open(s, messageAt(s, row).address);
  return true;
}
// Build the display string before truncation or line breaking. Never change
// the SMS payload, lookup key or modem destination.
template<size_t Size>
inline void displayText(const State& s, char (&text)[Size], const char* source) {
  const size_t length = std::strlen(source);
  if (length >= Size) { text[0] = 0; return; }
  std::memcpy(text, source, length + 1);
  for (char* p = text; *p; ++p) {
    if (*p < '0' || *p > '9') continue;
    if (s.contactsResult == contacts::LoadResult::error) {
      *p = '*';
      continue;
    }
    for (size_t i = 0; i < s.contactBook.count; ++i) {
      const char* number = s.contactBook.entries[i].number;
      if (*number == '+') ++number;
      if (*p != *number) continue;
      char* end = p;
      while (*number && *end) {
        if (*end == *number) ++number;
        else if (!std::strchr(" ()-.", *end)) break;
        ++end;
      }
      if (!*number && end > p) {
        std::memset(p, '*', end - p);
        p = end - 1;
        break;
      }
    }
  }
}

inline const char* displayPeer(const State& s, const char* address, char (&label)[contacts::nameCapacity]) {
  const char* name = addressLabel(s, address);
  if (name == address) return address;
  // A contact's free-form name can itself contain a saved number.
  displayText(s, label, name);
  return label;
}

inline bool unreadAhead(const ConversationView& view) {
  return view.unread && view.firstUnread >= view.first + view.visible;
}

inline bool canReply(const State& s) {
  return !s.demoMessages && s.contactsResult != contacts::LoadResult::error &&
         s.sms.inWindow(s.sms.position) && messages::validRecipient(s.sms.peer);
}
inline bool reply(State& s) {
  if (!canReply(s)) return false;
  s.compose = {};
  auto& f = s.compose;
  f.mode = ComposeMode::writing;
  f.field = ComposeField::body;
  f.reply = f.focused = true;
  std::strcpy(f.recipient, s.sms.peer);
  char body[messages::bodyCapacity];
  displayText(s, body, current(s).body);
  std::strncpy(f.context, body, sizeof(f.context) - 1);
  s.page = Page::composeMessage;
  return true;
}
inline bool move(State& s, size_t index) {
  auto& v = s.sms;
  if (index >= v.count || index == v.position) return false;
  s.messageFeedback = nullptr;
  v.position = index;
  if (!v.inWindow(index)) request(s, SmsRequest::move);
  return true;
}

inline bool details(State& s, size_t row) {
  if (row >= s.sms.visible) return false;
  s.sms.position = s.sms.first + row;
  s.messagePage = 0;
  s.messageFeedback = nullptr;
  s.page = Page::messageDetail;
  return true;
}

inline bool finishNumber(State& s) {
  auto& f = s.compose;
  if (!messages::validRecipient(f.recipient)) {
    f.feedback = "Enter 3-15 digits, optional +";
    f.focused = true;
    return true;
  }
  if (s.historyResult == messages::LoadResult::error) {
    f.feedback = "Message history unavailable";
    return true;
  }
  open(s, f.recipient);
  return true;
}

inline bool send(State& s) {
  auto& f = s.compose;
  f.focused = false;
  f.field = ComposeField::send;
  if (f.retryRisk && f.mode != ComposeMode::resend) {
    f.mode = ComposeMode::resend;
    f.confirm = false;
  } else {
    f.mode = ComposeMode::writing;
    f.sendRequested = true;
  }
  return true;
}

inline bool choose(State& s, bool confirm) {
  if (!confirm) return back(s);
  if (s.page == Page::messageDelete) {
    if (!s.sms.inWindow(s.sms.position)) return false;
    s.deleteId = s.sms.ids[s.sms.position - s.sms.first];
    return true;
  }
  if (s.compose.mode == ComposeMode::resend) return send(s);
  if (s.compose.mode == ComposeMode::uncertain) {
    // The attempt is durable. Returning to the thread must not send again.
    s.compose = {};
    s.page = Page::conversation;
    request(s, SmsRequest::latest);
    return true;
  }
  return closeDraft(s);
}
inline bool modal(const State& s) {
  return s.page == Page::messageDelete ||
      (s.page == Page::composeMessage && s.compose.mode != ComposeMode::writing &&
       s.compose.mode != ComposeMode::address);
}
inline bool type(State& s, char value) {
  auto& f = s.compose;
  const bool address = f.mode == ComposeMode::address;
  if (value == '\n') {
    if (address) return finishNumber(s);
    if (f.focused) {
      f.focused = false;
      f.field = ComposeField::send;
      return true;
    }
    if (f.field == ComposeField::send) return send(s);
    f.focused = true;
    return true;
  }
  if (!f.focused) {
    if (value != 's' && value != 'w') return false;
    f.field = f.field == ComposeField::send ? ComposeField::body : ComposeField::send;
    return true;
  }
  char* text = address ? f.recipient : f.body;
  size_t length = std::strlen(text);
  f.feedback = nullptr;
  if (value == '\b') {
    if (!length) return back(s);
    text[length - 1] = 0;
    return true;
  }
  if (value < ' ' || value > '~') return false;
  if (address && !(value >= '0' && value <= '9') && !(value == '+' && !length)) {
    f.feedback = "Use digits or a leading +";
    return true;
  }
  if (length + 1 >= (address ? sizeof(f.recipient) : sizeof(f.body))) {
    f.feedback = address ? "Number too long" : "One SMS only";
    return true;
  }
  text[length] = value;
  text[length + 1] = 0;
  if (!address && messages::septetCount(text) < 0 && text[std::strspn(text, " ")]) {
    text[length] = 0;
    f.feedback = "Unsupported symbol or SMS full";
  }
  return true;
}

inline bool key(State& s, char value) {
  auto& v = s.sms;
  if (s.compose.sending || s.compose.sendRequested || s.deleteId) return false;
  if (modal(s)) {
    bool& confirm = s.page == Page::messageDelete ? v.confirm : s.compose.confirm;
    if (value == '\n') return choose(s, confirm);
    if (value != 'w' && value != 's') return false;
    confirm = !confirm;
    return true;
  }
  if (s.page == Page::composeMessage) return type(s, value);
  if (inbox(s)) {
    if (!s.demoMessages && value == 'n' && s.historyResult != messages::LoadResult::error &&
        s.contactsResult != contacts::LoadResult::error) {
      s.compose = {};
      s.compose.focused = true;
      s.page = Page::composeMessage;
      return true;
    }
    if (!v.visible || !v.conversations) return false;
    if (value == '\n') return openRow(s, v.listIndex - v.first);
    if (value == 'w') return selectRow(s, v.listIndex ? v.listIndex - 1 : v.conversations - 1);
    if (value == 's') return selectRow(s, (v.listIndex + 1) % v.conversations);
  } else if (s.page == Page::conversation) {
    if (value == 'w' && v.position) return move(s, v.position - 1);
    if (value == 's') return move(s, v.position + 1);
    if (value == 'r') return reply(s);
    if (value == 'j' && v.unread) { request(s, SmsRequest::firstUnread); return true; }
    if (value == '\n') return details(s, v.position - v.first);
  } else if (s.page == Page::messageDetail) {
    if (!v.inWindow(v.position)) return false;
    if (value == 'd' && s.recordStore) {
      v.confirm = false;
      s.messageFeedback = nullptr;
      s.page = Page::messageDelete;
      return true;
    }
    if (value == 'w' && s.messagePage) { --s.messagePage; return true; }
    const char* body = current(s).body;
    if (value == 's' && body[messageOffset(body, s.messagePage + 1)]) {
      ++s.messagePage;
      return true;
    }
  }
  return false;
}

inline bool tap(State& s, int x, int y) {
  if (x < rowInset || x >= rowInset + rowWidth || y < top ||
      s.compose.sending || s.compose.sendRequested || s.deleteId) return false;
  auto& v = s.sms;
  if (y >= footer && y < footer + 34) {
    if (modal(s) || s.page == Page::composeMessage) {
      if (x >= 115 && x < 125) return false;
      if (modal(s)) return choose(s, x >= 125);
      if (x < 115) return back(s);
      return s.compose.mode == ComposeMode::address ? finishNumber(s) : send(s);
    }
    const bool prev = x < 74, next = x >= 166, center = x >= 81 && x < 159;
    if (inbox(s)) {
      if (prev && v.first) return selectRow(s, v.first - messagesPerPage);
      if (next && v.first + messagesPerPage < v.conversations) return selectRow(s, v.first + messagesPerPage);
      return center && conversations::key(s, 'n');
    }
    if (s.page == Page::conversation) {
      if (center) return reply(s);
      if (prev && v.first) return move(s, v.first - 1);
      if (next && unreadAhead(v)) return conversations::key(s, 'j');
      return next && move(s, v.first + v.visible);
    }
    if (s.page == Page::messageDetail)
      return conversations::key(s, prev ? 'w' : next ? 's' : center ? 'd' : 0);
  }
  if (modal(s)) return false;
  if (inbox(s)) return (y - top) % inboxPitch < 44 && openRow(s, (y - top) / inboxPitch);
  if (s.page == Page::conversation) {
    for (size_t i = 0; i < v.visible; ++i) {
      const int row = bubbleTop(v, i);
      const bool mine = messageAt(s, i).direction == messages::Direction::outgoing;
      if (y >= row && y < row + rowSize && (mine ? x >= 46 : x < 194)) return details(s, i);
    }
  }
  if (s.page == Page::composeMessage && s.compose.mode == ComposeMode::writing && y >= 141 && y < 216) {
    s.compose.field = ComposeField::body;
    s.compose.focused = true;
    return true;
  }
  return false;
}
}
