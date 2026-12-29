#pragma once
#include "notes.h"
#include "../os/hal/blob_store.h"
#include <cstdio>

namespace notes {
// One versioned blob per slot. Only titles and the active draft live in frame snapshots.
inline void slotKey(char (&key)[16], unsigned slot) {
  std::snprintf(key, sizeof(key), "note_v1_%u", slot);
}
struct Record {
  char title[titleLimit + 1];
  char body[bodyLimit + 1];
};
static_assert(sizeof(Record) == titleLimit + bodyLimit + 2, "Unexpected note padding");

inline bool validText(const char* text, size_t size, bool multiline) {
  for (size_t i = 0; i < size; ++i) {
    if (!text[i]) return true;
    if (multiline && text[i] == '\n') continue;
    if (text[i] < ' ' || text[i] > '~') return false;
  }
  return false;
}

inline bool readSlot(unsigned slot, Record& record) {
  char key[16];
  slotKey(key, slot);
  size_t size = sizeof(record);
  const auto result = storage::read(key, &record, size);
  if (result == storage::ReadResult::missing ||
      (result == storage::ReadResult::ok && size == 1 && !record.title[0])) {
    record.title[0] = 0;
    return true;
  }
  return result == storage::ReadResult::ok && size == sizeof(record) &&
         validText(record.title, sizeof(record.title), false) && hasTitle(record.title) &&
         validText(record.body, sizeof(record.body), true) && fits(record.body);
}

inline void service(State& s) {
  const auto action = s.pending;
  s.pending = Action::none;
  s.feedback = nullptr;
  Record record{};
  if (action == Action::load) {
    s.count = s.selected = 0;
    for (unsigned slot = 0; slot < capacity; ++slot) {
      if (!readSlot(slot, record)) {
        s.available = false;
        s.feedback = "Cannot load notes";
        return;
      }
      if (record.title[0]) {
        auto& item = s.items[s.count++];
        item.slot = slot;
        std::strcpy(item.title, record.title);
      }
    }
    s.available = true;
    return;
  }
  if (action == Action::open) {
    if (!readSlot(s.items[s.selected].slot, record) || !record.title[0]) {
      s.feedback = "Cannot open note";
      return;
    }
    std::strcpy(s.title, record.title);
    std::strcpy(s.body, record.body);
  } else if (action == Action::save || action == Action::remove) {
    size_t index = s.selected;
    if (s.creating) {
      // The list is in slot order, so the first gap is the first free slot.
      index = 0;
      while (index < s.count && s.items[index].slot == index) ++index;
    }
    char key[16];
    slotKey(key, s.creating ? index : s.items[index].slot);
    if (action == Action::save) {
      std::strcpy(record.title, s.title);
      std::strcpy(record.body, s.body);
    }
    // A one-byte empty marker frees a slot without needing a new backend API.
    if (!storage::write(key, &record, action == Action::save ? sizeof(record) : 1)) {
      s.feedback = action == Action::save ? "Save failed - retry" : "Delete failed - retry";
      return;
    }
    if (action == Action::remove) {
      for (size_t i = index + 1; i < s.count; ++i) s.items[i - 1] = s.items[i];
      if (--s.count && s.selected == s.count) --s.selected;
      s.screen = Screen::list;
      return;
    }
    if (s.creating) {
      for (size_t i = s.count; i > index; --i) s.items[i] = s.items[i - 1];
      ++s.count;
      s.selected = index;
      s.items[index].slot = index;
    }
    std::strcpy(s.items[index].title, s.title);
  } else return;
  s.creating = s.dirty = false;
  s.screen = Screen::detail;
}
}
