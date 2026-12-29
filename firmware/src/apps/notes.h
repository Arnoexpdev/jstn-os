#pragma once
#include <cstddef>
#include <cstring>

namespace notes {
constexpr size_t capacity = 10, perPage = 5;
constexpr size_t titleLimit = 30, columns = 32, lines = 10, bodyLimit = columns * lines;
constexpr int titleY = 89, bodyY = 139, lineHeight = 11, buttonsY = 277;
constexpr char left = 2, right = 6;

enum class Screen { list, detail, editor, confirmDelete, confirmDiscard };
enum class Action { none, load, open, save, remove };
enum class Field { title, body, save };

struct Item {
  char title[titleLimit + 1]{};
  unsigned slot = 0;
};

struct State {
  Item items[capacity]{};
  size_t count = 0, selected = 0;
  Screen screen = Screen::list;
  Action pending = Action::none;
  Field field = Field::title;
  bool available = false, creating = false, dirty = false;
  char title[titleLimit + 1]{};
  char body[bodyLimit + 1]{};
  size_t cursor = 0;
  const char* feedback = nullptr;  // Static UI strings only.

  size_t start() const { return selected / perPage * perPage; }
  bool typing() const { return screen == Screen::editor && field != Field::save; }
};

// Share the same line boundaries for painting, cursor placement and validation.
inline size_t lineEnd(const char* body, size_t start) {
  size_t end = start;
  while (end - start < columns && body[end] && body[end] != '\n') ++end;
  return end;
}
inline bool fits(const char* body) {
  size_t start = 0;
  for (size_t i = 0; i < lines; ++i) {
    const size_t end = lineEnd(body, start);
    if (!body[end]) return true;
    start = end + (body[end] == '\n');
  }
  return false;
}
inline bool hasTitle(const char* title) {
  return title[std::strspn(title, " ")] != '\0';
}

inline bool back(State& s) {
  s.feedback = nullptr;
  switch (s.screen) {
    case Screen::list: return false;
    case Screen::detail: s.screen = Screen::list; break;
    case Screen::editor:
      s.screen = s.dirty ? Screen::confirmDiscard : (s.creating ? Screen::list : Screen::detail);
      break;
    case Screen::confirmDelete: s.screen = Screen::detail; break;
    case Screen::confirmDiscard: s.screen = Screen::editor; break;
  }
  return true;
}

inline void focus(State& s, Field field) {
  s.field = field;
  s.feedback = nullptr;
  s.cursor = std::strlen(field == Field::title ? s.title : s.body);
}

inline bool edit(State& s, char value) {
  const bool title = s.field == Field::title;
  char* text = title ? s.title : s.body;
  const size_t length = std::strlen(text);
  size_t& pos = s.cursor;
  s.feedback = nullptr;
  if (value == '\n') {
    focus(s, title ? Field::body : Field::save);
    return true;
  }
  if (value == left || value == right) {
    if (value == left && pos) --pos;
    if (value == right && pos < length) ++pos;
    return true;
  }
  if (value == '\b') {
    if (!pos) return false;
    std::memmove(text + pos - 1, text + pos, length - pos + 1);
    --pos;
  } else {
    if (value == '\r' && !title) value = '\n';
    else if (value < ' ' || value > '~') return false;
    if (length == (title ? titleLimit : bodyLimit)) {
      s.feedback = title ? "Title full" : "Note full";
      return true;
    }
    std::memmove(text + pos + 1, text + pos, length - pos + 1);
    text[pos] = value;
    if (!title && !fits(text)) {
      std::memmove(text + pos, text + pos + 1, length - pos + 1);
      s.feedback = "Note full";
      return true;
    }
    ++pos;
  }
  s.dirty = true;
  return true;
}

inline bool key(State& s, char value) {
  if (s.typing()) return edit(s, value);
  if (value == '\b') return back(s);
  const bool enter = value == '\n';
  switch (s.screen) {
    case Screen::list:
      if (!s.available) return false;
      if (value == 'n') {
        if (s.count == capacity) {
          s.feedback = "Full - delete a note first";
          return true;
        }
        s.creating = true;
        s.dirty = false;
        s.title[0] = s.body[0] = 0;
        s.screen = Screen::editor;
        focus(s, Field::title);
      } else if (s.count && enter) {
        s.pending = Action::open;
      } else if (s.count && (value == 'w' || value == 's')) {
        s.selected = (s.selected + (value == 'w' ? s.count - 1 : 1)) % s.count;
        s.feedback = nullptr;
      } else return false;
      break;
    case Screen::detail:
      if (value == 'd') s.screen = Screen::confirmDelete;
      else if (value == 'e' || enter) {
        s.screen = Screen::editor;
        focus(s, Field::title);
      } else return false;
      break;
    case Screen::editor:
      if (enter) {
        if (hasTitle(s.title)) s.pending = Action::save;
        else {
          focus(s, Field::title);
          s.feedback = "Title required";
        }
      } else if (value == 'w' || value == 's') focus(s, value == 'w' ? Field::body : Field::title);
      else return false;
      break;
    case Screen::confirmDelete:
      if (!enter) return false;
      s.pending = Action::remove;
      break;
    case Screen::confirmDiscard:
      if (!enter) return false;
      s.screen = Screen::list;
      s.dirty = false;
      break;
  }
  return true;
}
}
