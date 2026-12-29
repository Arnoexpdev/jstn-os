#pragma once
#include "conversations.h"
#include <cstdio>
#include <ctime>

namespace conversations {
constexpr uint16_t ink = 0, paper = 65535;

inline const char* statusName(messages::Status result) {
  switch (result) {
    case messages::Status::sent: return "Sent";
    case messages::Status::failed: return "Failed";
    case messages::Status::uncertain: return "Uncertain";
    case messages::Status::queued: return "Queued";
    case messages::Status::received: return "Received";
  }
  return "";
}
inline const char* stamp(const messages::Message& m, char (&buf)[24], bool full = false) {
  if (!full && m.direction == messages::Direction::outgoing) return statusName(m.status);
  const auto seconds = static_cast<time_t>(m.unixSeconds);
  struct tm utc {};
  if (m.unixSeconds && seconds >= 0 && static_cast<uint64_t>(seconds) == m.unixSeconds &&
      gmtime_r(&seconds, &utc) && strftime(buf, sizeof(buf), full ? "%d %b %Y %H:%M UTC" : "%H:%MZ", &utc))
    return buf;
  return full ? "Time unavailable" : "";
}

template<class Canvas>
void text(Canvas& p, int x, int y, const char* value, size_t cells = 36) {
  char line[37];
  if (cells >= sizeof(line)) cells = sizeof(line) - 1;
  size_t used = 0;
  while (*value && used < cells) {
    const auto ch = static_cast<uint8_t>(*value++);
    if ((ch & 0xc0) == 0x80 || ch == '\r') continue;
    line[used++] = ch == '\n' ? ' ' : ch >= ' ' && ch <= '~' ? char(ch) : '?';
  }
  if (*value && cells >= 3) std::memcpy(line + cells - 3, "...", 3);
  line[used] = 0;
  p.setCursor(x, y);
  p.print(line);
}

template<class Canvas>
void button(Canvas& p, int x, int width, const char* label, bool selected = false) {
  if (selected) p.fillRect(x, footer, width, 34, ink);
  else p.drawRect(x, footer, width, 34, ink);
  p.setTextColor(selected ? paper : ink);
  text(p, x + (width - 6 * int(std::strlen(label))) / 2, footer + 13, label);
  p.setTextColor(ink);
}
template<class Canvas>
void actions(Canvas& p, const char* cancel, const char* accept, int focus) {
  button(p, 12, 103, cancel, focus == 0);
  button(p, 125, 103, accept, focus == 1);
}

template<class Canvas>
void drawList(Canvas& p, const State& s) {
  const auto& v = s.sms;
  if (s.historyResult == messages::LoadResult::error) {
    text(p, 12, 96, "Cannot read messages");
    text(p, 12, 116, "Go back and reopen Messages.");
    return;
  }
  if (!v.visible) {
    text(p, 24, 144, "No conversations yet");
    if (!s.demoMessages && s.contactsResult != contacts::LoadResult::error) text(p, 24, 164, "Press N or tap New to start.");
  }
  for (size_t i = 0; i < v.visible; ++i) {
    const auto& m = messageAt(s, i);
    const int y = top + i * inboxPitch;
    const bool selected = v.first + i == v.listIndex;
    if (selected) p.fillRect(12, y, 216, 44, ink);
    else p.drawFastHLine(12, y + 44, 216, ink);
    p.setTextColor(selected ? paper : ink);
    char info[24];
    if (v.badges[i]) {
      p.setTextSize(2);
      text(p, 15, y + 13, "*");
      p.setTextSize(1);
      std::snprintf(info, sizeof(info), "%u", unsigned(v.badges[i]));
      text(p, 27, y + 16, info);
    }
    const char* when = stamp(m, info);
    const auto length = std::strlen(when);
    char name[contacts::nameCapacity];
    text(p, 48, y + 8, displayPeer(s, m.address, name), 28 - length);
    text(p, 222 - int(length) * 6, y + 8, when);
    char body[messages::bodyCapacity];
    displayText(s, body, m.body);
    const bool mine = m.direction == messages::Direction::outgoing;
    if (mine) text(p, 48, y + 26, "You:");
    text(p, mine ? 78 : 48, y + 26, body, mine ? 24 : 29);
    p.setTextColor(ink);
  }
  if (v.visible) {
    text(p, 12, 264, s.demoMessages ? "Sample messages" : "W/S choose");
    char pages[20];
    std::snprintf(pages, sizeof(pages), "%u / %u", unsigned(v.first / messagesPerPage + 1),
                  unsigned((v.conversations + messagesPerPage - 1) / messagesPerPage));
    text(p, 228 - int(std::strlen(pages)) * 6, 264, pages);
  }
  if (v.first) button(p, 12, 62, "< Prev");
  if (s.contactsResult == contacts::LoadResult::error) text(p, 81, 289, "No lookup");
  else if (!s.demoMessages) button(p, 81, 78, "New (N)");
  if (v.first + v.visible < v.conversations) button(p, 166, 62, "Next >");
}

template<class Canvas>
void drawThread(Canvas& p, const State& s) {
  const auto& v = s.sms;
  if (v.inWindow(v.divider)) {
    const int y = bubbleTop(v, v.divider - v.first) - 14;
    p.drawFastHLine(12, y + 3, 67, ink);
    p.drawFastHLine(161, y + 3, 67, ink);
    char label[20];
    std::snprintf(label, sizeof(label), "%u new", unsigned(v.dividerCount));
    text(p, 120 - int(std::strlen(label)) * 3, y, label);
  }
  for (size_t i = 0; i < v.visible; ++i) {
    const auto& m = messageAt(s, i);
    const bool mine = m.direction == messages::Direction::outgoing;
    const int x = mine ? 46 : 12, y = bubbleTop(v, i);
    p.drawRect(x, y, 182, rowSize, ink);
    if (v.first + i == v.position) p.drawRect(x + 2, y + 2, 178, rowSize - 4, ink);
    char time[24];
    const auto* label = stamp(m, time);
    char name[contacts::nameCapacity];
    text(p, x + 8, y + 7, mine ? "You" : displayPeer(s, m.address, name), 17);
    text(p, x + 174 - int(std::strlen(label)) * 6, y + 7, label);
    char body[messages::bodyCapacity];
    displayText(s, body, m.body);
    // Keep an explicit continuation marker for multi-line or long texts.
    if (clipped(m.body)) {
      text(p, x + 8, y + 21, body, bubbleColumns);
      text(p, x + 8, y + 32, m.unread ? "* Open to read" : "Open for full text");
    } else if (std::strlen(body) > bubbleColumns) {
      const char split = body[bubbleColumns];
      body[bubbleColumns] = 0;
      text(p, x + 8, y + 21, body);
      body[bubbleColumns] = split;
      text(p, x + 8, y + 32, body + bubbleColumns);
    } else text(p, x + 8, y + 25, body);
  }
  const bool replyEnabled = canReply(s);
  text(p, 12, 260, s.messageFeedback ? s.messageFeedback :
       replyEnabled ? "W/S move           Enter: details" : "Read only          Enter: details");
  if (v.first) button(p, 12, 62, "< Older");
  if (replyEnabled) button(p, 81, 78, "Reply (R)");
  if (unreadAhead(v)) {
    char count[20];
    std::snprintf(count, sizeof(count), "%u new J", unsigned(v.unread));
    button(p, 166, 62, count);
  } else if (v.first + v.visible < v.count) button(p, 166, 62, "Newer >");
}

template<class Canvas>
void drawDetail(Canvas& p, const State& s) {
  if (!s.sms.inWindow(s.sms.position)) return;
  const auto& m = current(s);
  char body[messages::bodyCapacity], time[24];
  displayText(s, body, m.body);
  const bool mine = m.direction == messages::Direction::outgoing;
  text(p, 12, 81, mine ? "To" : "From");
  char name[contacts::nameCapacity];
  text(p, 42, 81, displayPeer(s, m.address, name), 31);
  text(p, 12, 96, m.status == messages::Status::sent ? "Sent to network" : statusName(m.status));
  text(p, 12, 111, stamp(m, time, true));
  if (s.page == Page::messageDelete) {
    text(p, 12, 147, body);
    text(p, 12, 196, "Delete this text?");
    text(p, 12, 218, s.messageFeedback ? s.messageFeedback : "Other messages will stay.");
    actions(p, "Cancel", "Delete", s.sms.confirm);
    return;
  }
  if (s.messageFeedback) text(p, 12, 122, s.messageFeedback);
  const size_t start = messageOffset(body, s.messagePage);
  const size_t end = messageOffset(body, s.messagePage + 1);
  int x = 12, y = 134;
  for (size_t i = start; i < end; ++i) {
    const auto ch = static_cast<uint8_t>(body[i]);
    if (ch == '\r' || (ch & 0xc0) == 0x80) continue;
    if (ch == '\n' || x >= 228) {
      x = 12;
      y += 11;
      if (ch == '\n') continue;
    }
    p.setCursor(x, y);
    p.write(ch >= ' ' && ch <= '~' ? ch : '?');
    x += 6;
  }
  if (s.messagePage) button(p, 12, 62, "< Prev");
  if (s.recordStore) button(p, 81, 78, "Delete (D)");
  if (body[end]) button(p, 166, 62, "Next >");
}

template<class Canvas>
void drawCompose(Canvas& p, const State& s) {
  const auto& f = s.compose;
  if (f.mode == ComposeMode::address) {
    text(p, 12, 86, "To");
    p.drawRect(12, 99, 216, 39, ink);
    const char* label = addressLabel(s, f.recipient);
    char input[37];
    displayText(s, input, label);
    if (label == f.recipient) {
      // Conceal matching prefixes during typing, even before the full match.
      const char* digits = label + (*label == '+');
      for (size_t i = 0; i < s.contactBook.count; ++i) {
        const auto* saved = s.contactBook.entries[i].number;
        if (*saved == '+') ++saved;
        if (!std::strncmp(saved, digits, std::strlen(digits))) {
          std::memset(input, '*', std::strlen(input));
          break;
        }
      }
    }
    std::strcat(input, "_");
    text(p, 22, 115, input, 32);
    text(p, 12, 160, "Use Alt for digits and symbols.");
    text(p, 12, 182, "Saved numbers stay private.");
    text(p, 12, 229, f.feedback ? f.feedback : "Enter continues to this number.");
    actions(p, "Cancel", "Next", 1);
    return;
  }
  char name[contacts::nameCapacity];
  text(p, 12, 83, displayPeer(s, f.recipient, name));
  if (f.context[0]) text(p, 12, 100, f.context, 34);
  text(p, 12, 127, "Message");
  char counter[18];
  const int units = messages::septetCount(f.body);
  std::snprintf(counter, sizeof(counter), "%u/160", units < 0 ? unsigned(std::strlen(f.body)) : unsigned(units));
  text(p, 228 - int(std::strlen(counter)) * 6, 127, counter);
  p.drawRect(12, 141, 216, 75, ink);
  char body[sizeof(f.body)];
  displayText(s, body, f.body);
  size_t n = 0;
  for (; body[n]; ++n) {
    p.setCursor(18 + (n % 34) * 6, 150 + (n / 34) * 12);
    p.print(body[n]);
  }
  if (f.mode == ComposeMode::writing && f.focused)
    text(p, 18 + (n % 34) * 6, 150 + (n / 34) * 12, "_");
  if (f.mode == ComposeMode::discard) {
    text(p, 12, 235, "Discard this draft?");
    actions(p, "Keep editing", "Discard", f.confirm);
  } else if (f.mode == ComposeMode::uncertain || f.mode == ComposeMode::resend) {
    const bool retry = f.mode == ComposeMode::resend;
    text(p, 12, 227, retry ? "Send this text again?" : f.feedback);
    text(p, 12, 242, "It may have gone through already.");
    text(p, 12, 257, "Check before sending again.");
    actions(p, "Keep draft", retry ? "Send again" : "View thread", f.confirm);
  } else {
    text(p, 12, 231, f.feedback ? f.feedback : f.focused ? "Enter selects Send." :
         f.field == ComposeField::body ? "Enter to edit" : "Enter to send. W/S to edit.");
    if (f.newArrival) text(p, 12, 247, "* New SMS. Draft kept.");
    if (!f.sending) actions(p, "Cancel", f.retryRisk ? "Review retry" : "Send",
                            f.field == ComposeField::send ? 1 : -1);
  }
}

template<class Canvas>
void draw(Canvas& p, const State& s) {
  text(p, 12, 48, "< Back");
  if (s.page == Page::conversation) {
    char name[contacts::nameCapacity];
    const char* title = displayPeer(s, s.sms.peer, name);
    if (std::strlen(title) <= 12) p.setTextSize(2);
    text(p, 82, 45, title, 24);
  } else {
    p.setTextSize(2);
    const char* title = s.page == Page::messageDelete ? "Delete SMS" :
                        s.page == Page::composeMessage && s.compose.reply ? "Reply" : pageName(s);
    text(p, 82, 45, title, 12);
  }
  p.setTextSize(1);
  p.drawFastHLine(12, 70, 216, ink);
  if (inbox(s)) drawList(p, s);
  else if (s.page == Page::conversation) drawThread(p, s);
  else if (s.page == Page::composeMessage) drawCompose(p, s);
  else drawDetail(p, s);
}
}
