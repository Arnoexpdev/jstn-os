#pragma once
#include "model.h"
#include "../os/hal/files.h"
#include <cstdio>

namespace online {
constexpr unsigned maxAnswer = 1536, turns = 4;
struct Pair {
  char question[maxPrompt + 1], answer[maxAnswer + 1];
};
struct Thread {
  uint32_t sequence, count;
  char title[28];
  Pair pair[turns];
};
static_assert(sizeof(Thread) == 7468, "chat v1 layout");
inline uint32_t checksum(const Thread& t) {
  uint32_t hash = 2166136261u;
  const auto* b = reinterpret_cast<const uint8_t*>(&t);
  for (unsigned i = 0; i < sizeof(t); ++i) hash = (hash ^ b[i]) * 16777619u;
  return hash;
}
inline bool valid(const Thread& t) {
  if (t.count > turns || t.title[25] || (t.count && (!t.sequence || !t.title[0]))) return false;
  for (unsigned i = 0; i < t.count; ++i) {
    const Pair& p = t.pair[i];
    if (!p.question[0] || !p.answer[0] || p.question[maxPrompt] || p.answer[maxAnswer]) return false;
  }
  return true;
}
class History {
  records::Files& files;
  Provider owner = Provider::openai;
  Thread current;
  unsigned active = maxChats;
  uint32_t latest = 0;
  using Status = records::Status;
  const char* name(unsigned i) const {
    static const char* const openai[] = {"chat1_0","chat1_1","chat1_2","chat1_3","chat1_4"};
    static const char* const gemini[] = {"gem1_0","gem1_1","gem1_2","gem1_3","gem1_4"};
    return owner == Provider::gemini ? gemini[i] : openai[i];
  }
  bool read(unsigned slot) {
    int fd;
    std::memset(&current, 0, sizeof(current));
    auto result = files.open(name(slot), false, fd);
    if (result == Status::missing) return true;
    if (result != Status::ok) return false;
    size_t n = 0;
    uint32_t check = 0;
    uint8_t tail;
    const bool ok = files.read(fd, reinterpret_cast<uint8_t*>(&current), sizeof(current), n) == Status::ok &&
        n == sizeof(current) && files.read(fd, reinterpret_cast<uint8_t*>(&check), sizeof(check), n) == Status::ok &&
        n == sizeof(check) && files.read(fd, &tail, 1, n) == Status::ok && n == 0 &&
        check == checksum(current) && valid(current);
    return files.close(fd, false) == Status::ok && ok;
  }
  bool publish(unsigned slot) {
    int fd;
    const char* staged = owner == Provider::gemini ? "gem1_tmp" : "chat1_tmp";
    if (files.open(staged, true, fd) != Status::ok) return false;
    const uint32_t check = checksum(current);
    bool ok = files.write(fd, reinterpret_cast<const uint8_t*>(&current), sizeof(current)) == Status::ok &&
              files.write(fd, reinterpret_cast<const uint8_t*>(&check), sizeof(check)) == Status::ok;
    if (files.close(fd, ok) == Status::ok && ok && files.publish(staged, name(slot)) == Status::ok) return true;
    files.discard(staged);
    return false;
  }
  void remember(Model& m, unsigned slot) {
    unsigned pos = 0;
    while (pos < m.count && m.recent[pos].sequence > current.sequence) ++pos;
    for (unsigned i = m.count; i > pos; --i) m.recent[i] = m.recent[i-1];
    Recent& item = m.recent[pos];
    item.slot = slot;
    item.sequence = current.sequence;
    std::memcpy(item.title, current.title, sizeof(item.title));
    ++m.count;
    latest = m.recent[0].sequence;
  }
  void drop(Model& m, unsigned i) {
    while (i + 1 < m.count) { m.recent[i] = m.recent[i+1]; ++i; }
    m.recent[--m.count] = {};
  }
  void clear() {
    std::memset(&current, 0, sizeof(current));
    active = maxChats;
  }

 public:
  explicit History(records::Files& f) : files(f) { clear(); }
  const Thread& thread() const { return current; }
  bool belongsTo(Provider p) const { return owner == p; }

  bool list(Model& m) {
    owner = m.provider;
    m.page = m.pages = 0;
    for (auto& item : m.recent) item = {};
    std::memset(m.lines, 0, sizeof m.lines);
    std::memset(m.heading, 0, sizeof m.heading);
    m.count = latest = 0;
    m.historyError = false;
    for (unsigned slot = 0; slot < maxChats; ++slot) {
      if (!read(slot)) { m.historyError = true; continue; }
      if (current.count) remember(m, slot);
    }
    clear();
    return !m.historyError;
  }
  bool open(Model& m, unsigned i) {
    if (!belongsTo(m.provider) || i >= m.count) return false;
    const Recent& item = m.recent[i];
    if (!read(item.slot) || !current.count || current.sequence != item.sequence) {
      clear();
      m.pages = 0;
      m.historyError = true;
      return false;
    }
    active = item.slot;
    m.draft[0] = 0;
    m.go(Screen::chat);
    show(m, true);
    return true;
  }
  bool remove(Model& m, unsigned i) {
    if (!belongsTo(m.provider) || i >= m.count || m.historyError) return false;
    unsigned slot = m.recent[i].slot;
    const unsigned previous = active;
    clear();
    bool ok = publish(slot);
    if (ok) drop(m, i);
    if (previous < maxChats && (!ok || previous != slot)) {
      if (read(previous) && current.count) active = previous;
      else {
        clear();
        m.historyError = true;
        m.pages = m.page = 0;
        return false;
      }
    }
    else {
      if (previous < maxChats) m.draft[0] = 0;
      m.pages = m.page = 0;
    }
    return ok;
  }
  bool append(Model& m, const char* answer) {
    if (!belongsTo(m.provider) || m.historyError || !*answer || std::strlen(answer) > maxAnswer ||
        !*m.draft || latest == UINT32_MAX) return false;
    unsigned slot = active;
    if (slot == maxChats) {
      if (m.count == maxChats) slot = m.recent[maxChats-1].slot;
      else {
        unsigned used = 0;
        for (unsigned i = 0; i < m.count; ++i) used |= 1u << m.recent[i].slot;
        slot = 0;
        while (used & (1u << slot)) ++slot;
      }
      std::snprintf(current.title, sizeof(current.title), "%.25s", m.draft);
    }
    if (current.count == turns) {
      std::memmove(current.pair, current.pair+1, (turns-1)*sizeof(Pair));
      --current.count;
    }
    Pair& p = current.pair[current.count++];
    std::memset(&p, 0, sizeof(p));
    std::strcpy(p.question, m.draft);
    std::strcpy(p.answer, answer);
    current.sequence = latest + 1;
    const bool saved = publish(slot);
    if (saved) {
      for (unsigned i = 0; i < m.count; ++i)
        if (m.recent[i].slot == slot) { drop(m, i); break; }
      remember(m, slot);
      active = slot;
    } else m.historyError = true;
    m.draft[0] = 0;
    show(m, true);
    return saved;
  }
  // Start at the newest exchange. Walk once to count, then project the
  // requested page. Never copy the whole thread into a display snapshot.
  void show(Model& m, bool newest = false) const {
    if (!current.count) { m.pages = m.page = 0; return; }
    for (int pass = 0; pass < 2; ++pass) {
      unsigned line = 0;
      auto add = [&](const char* s, bool heading) {
        while (*s) {
          size_t n = 0, space = 0;
          while (s[n] && s[n] != '\n' && n < columns) {
            if (s[n] == ' ') space = n;
            ++n;
          }
          if (n == columns && s[n] && s[n] != '\n' && space) n = space;
          if (pass && line / rows == m.page) {
            m.heading[line % rows] = heading;
            char* dest = m.lines[line % rows];
            std::memcpy(dest, s, n);
            dest[n] = 0;
          }
          ++line;
          s += n;
          if (*s == ' ' || *s == '\n') ++s;
        }
      };
      if (pass) {
        std::memset(m.lines, 0, sizeof(m.lines));
        std::memset(m.heading, 0, sizeof(m.heading));
      }
      for (unsigned i = 0; i < current.count; ++i) {
        if (i) line = (line + rows - 1) / rows * rows;
        if (newest && i + 1 == current.count) m.page = line / rows;
        add("YOU", true);
        add(current.pair[i].question, false);
        add("AI", true);
        add(current.pair[i].answer, false);
      }
      m.pages = (line + rows - 1) / rows;
    }
  }
};
}
