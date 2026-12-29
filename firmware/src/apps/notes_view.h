#pragma once
#include "notes.h"

namespace notes {
constexpr int firstY = 77, rowStep = 38, height = 32, margin = 12, width = 216;
constexpr int textX = 24, textY = bodyY + 7;
constexpr int split = 115, second = 125, endX = margin + width;

inline bool tap(State& s, int x, int y) {
  if (x < margin || x >= endX || y < firstY) return false;
  if (y >= buttonsY && y < buttonsY + height) {
    if (s.screen == Screen::list) {
      if (!s.available) return false;
      if (x >= 72 && x < 168) return key(s, 'n');
      if (x < 64 && s.start()) s.selected = s.start() - perPage;
      else if (x >= 176 && s.start() + perPage < s.count) s.selected = s.start() + perPage;
      else return false;
      s.feedback = nullptr;
      return true;
    }
    if (x >= split && x < second) return false;
    if (s.screen == Screen::detail) return key(s, x < split ? 'e' : 'd');
    if (s.screen == Screen::editor) {
      if (x < split) {
        if (s.field != Field::body) focus(s, Field::body);
        return edit(s, '\r');
      }
      focus(s, Field::save);
      return key(s, '\n');
    }
    return x < split ? back(s) : key(s, '\n');
  }
  if (s.screen == Screen::list && s.available) {
    const size_t row = (y - firstY) / rowStep;
    if (row >= perPage || (y - firstY) % rowStep >= height || s.start() + row >= s.count)
      return false;
    s.selected = s.start() + row;
    return key(s, '\n');
  }
  if (s.screen != Screen::editor) return false;
  const size_t column = x < textX ? 0 : (x - textX + 3) / 6;
  if (y >= titleY && y < titleY + height) {
    focus(s, Field::title);
    if (column < s.cursor) s.cursor = column;
    return true;
  }
  if (y >= bodyY && y < bodyY + int(lines) * lineHeight + 12) {
    focus(s, Field::body);
    size_t start = 0;
    for (size_t row = 0; row < lines; ++row) {
      const size_t end = lineEnd(s.body, start);
      if (y < textY + int(row + 1) * lineHeight) {
        s.cursor = start + column < end ? start + column : end;
        break;
      }
      if (!s.body[end]) break;
      start = end + (s.body[end] == '\n');
    }
    return true;
  }
  return false;
}

template<class Canvas>
void button(Canvas& panel, int x, int w, const char* label, bool selected = false) {
  if (selected) panel.fillRect(x, buttonsY, w, height, 0);
  else panel.drawRect(x, buttonsY, w, height, 0);
  panel.setTextColor(selected ? 65535 : 0);
  panel.setCursor(x + (w - int(std::strlen(label)) * 6) / 2, buttonsY + 12);
  panel.print(label);
  panel.setTextColor(0);
}

template<class Canvas>
void draw(Canvas& panel, const State& s) {
  if (s.screen == Screen::list) {
    if (!s.available || !s.count) {
      panel.setCursor(24, 146);
      panel.print(s.available ? "No notes yet" : "Notes unavailable");
      panel.setCursor(24, 164);
      panel.print(s.available ? "Press N or tap New to start." : "Go back and reopen Notes.");
    } else {
      for (size_t row = 0; row < perPage && s.start() + row < s.count; ++row) {
        const size_t i = s.start() + row;
        const int y = firstY + row * rowStep;
        if (i == s.selected) panel.fillRect(margin, y, width, height, 0);
        else panel.drawRect(margin, y, width, height, 0);
        panel.setTextColor(i == s.selected ? 65535 : 0);
        panel.setCursor(textX, y + 12);
        panel.print(s.items[i].title);
        panel.setTextColor(0);
      }
    }
    panel.setCursor(margin, 265);
    if (s.feedback) panel.print(s.feedback);
    else if (s.available && s.count) {
      panel.print(unsigned(s.selected + 1));
      panel.print(" / ");
      panel.print(unsigned(s.count));
      panel.print("    W/S + Enter to open");
    }
    if (s.available) button(panel, 72, 96, "New (N)");
    if (s.start()) button(panel, margin, 52, "< Prev");
    if (s.start() + perPage < s.count) button(panel, 176, 52, "Next >");
    return;
  }

  if (s.screen == Screen::confirmDelete || s.screen == Screen::confirmDiscard) {
    const bool remove = s.screen == Screen::confirmDelete;
    panel.setCursor(margin, 105);
    panel.print(remove ? "Delete this note?" : "Discard unsaved changes?");
    panel.setCursor(margin, 130);
    panel.print(s.title);
    panel.setCursor(margin, 166);
    panel.print(s.feedback ? s.feedback : "Enter confirms. Back cancels.");
    button(panel, margin, split - margin, "Cancel");
    button(panel, second, endX - second, remove ? "Delete" : "Discard");
    return;
  }

  const bool editing = s.screen == Screen::editor;
  panel.setCursor(margin, 77);
  panel.print(editing ? (s.creating ? "New note / Title" : "Edit note / Title") : "Title");
  panel.drawRect(margin, titleY, width, height, 0);
  panel.setCursor(textX, titleY + 12);
  panel.print(s.title);
  if (editing && s.field == Field::title)
    panel.drawFastHLine(textX + s.cursor * 6, titleY + 21, 5, 0);
  panel.setCursor(margin, 127);
  panel.print("Body");
  panel.drawRect(margin, bodyY, width, lines * lineHeight + 12, 0);
  size_t start = 0;
  for (size_t row = 0; row < lines; ++row) {
    const int y = textY + row * lineHeight;
    const size_t end = lineEnd(s.body, start);
    panel.setCursor(textX, y);
    for (size_t i = start; i < end; ++i) panel.print(s.body[i]);
    if (editing && s.field == Field::body && s.cursor >= start &&
        (s.cursor < end || (s.cursor == end && (!s.body[end] || s.body[end] == '\n'))))
      panel.drawFastHLine(textX + (s.cursor - start) * 6, y + 9, 5, 0);
    if (!s.body[end]) break;
    start = end + (s.body[end] == '\n');
  }
  if (editing) {
    panel.setCursor(margin, 265);
    panel.print(s.feedback ? s.feedback : s.typing() ? "Enter: next field" : "Enter: save   W/S: edit");
  }
  button(panel, margin, split - margin, editing ? "+ Line" : "Edit (E)");
  button(panel, second, endX - second, editing ? "Save" : "Delete (D)", editing && !s.typing());
}
}
