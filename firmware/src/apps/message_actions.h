#pragma once

#include "conversations.h"
#include "../os/hal/files.h"

namespace apps {
template<class Native>
inline void applyMessageActions(bool& changed) {
  auto& s = Native::state();
  const auto seen = s.displayed;
  s.displayed = {};
  const auto deleting = s.deleteId;
  s.deleteId = 0;
  const auto jumpCount = [&]() { return conversations::unreadAhead(s.sms) ? s.sms.unread : 0; };
  const auto previousJumpCount = jumpCount();
  bool refresh = false;
  bool failed = false;
  for (const uint32_t id : seen.ids) {
    if (!id || id == deleting || !s.unreadCount) continue;
    if (Native::smsRecords().markRead(id) == messages::ChangeResult::saved) refresh = true;
    else failed = true;
  }
  if (failed && conversations::active(s)) {
    s.messageFeedback = "Could not mark as read";
    changed = true;
  }
  if (deleting && s.page == shell::Page::messageDelete) {
    const auto result = conversations::current(s).direction == messages::Direction::incoming
                            ? Native::smsRecords().removeIncoming(deleting)
                            : Native::smsRecords().removeRecord(deleting);
    if (result == messages::ChangeResult::saved) {
      s.page = shell::Page::conversation;
      s.sms.divider = shell::noUnread;
      s.messageFeedback = nullptr;
      refresh = true;
    } else {
      s.messageFeedback = "Could not delete message";
      s.sms.confirm = false;
    }
    changed = true;
  }
  if (refresh) {
    if (Native::refreshSmsHistory() != records::Status::ok) {
      Native::serial().println("sms history refresh failed after message action");
      changed = true;
    }
    // The status strip updates independently. A read acknowledgment alone
    // need not repaint the same bubbles and divider on e-paper.
    if (conversations::inbox(s) || (s.page == shell::Page::conversation &&
        jumpCount() != previousJumpCount)) changed = true;
  }
}
}
