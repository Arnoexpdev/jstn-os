#include "apps/notes_store.h"
#include "headless/fixture_storage.h"
#include "shell/shell.h"
#include <cassert>
#include <cstring>

int main() {
  shell::State state;
  auto& book = state.notebook;
  using notes::Screen;
  auto service = [&] {
    if (book.pending != notes::Action::none) notes::service(book);
  };
  auto tap = [&](int x, int y) {
    assert(shell::tap(state, x, y));
    service();
  };
  auto type = [&](const char* text) {
    while (*text) {
      assert(shell::key(state, *text++));
      service();
    }
  };
  auto enter = [&] {
    tap(120, 260);
    assert(state.selection == shell::notesApp && book.screen == Screen::list);
  };
  enter();
  assert(book.available && !book.count);
  tap(120, 296);
  type("  \n\n\n");
  assert(book.feedback && book.field == notes::Field::title && !book.count);
  type("\b\bTrip\nBread\rTea");
  tap(24, 146);
  type("1 ");
  fixture::failWrites(true);
  tap(160, 290);
  assert(book.screen == Screen::editor && book.feedback && !book.count);
  fixture::failWrites(false);
  type("\n");
  assert(book.count == 1 && book.screen == Screen::detail);
  type("\b\b");
  enter();
  assert(book.count == 1 && !std::strcmp(book.items[0].title, "Trip"));
  tap(24, 87);
  assert(!std::strcmp(book.body, "1 Bread\nTea"));
  type("e!\n!");
  tap(20, 46);
  assert(book.screen == Screen::confirmDiscard);
  type("\b");
  assert(book.typing());
  tap(20, 46);
  type("\n\n");
  assert(!std::strcmp(book.title, "Trip") && !std::strcmp(book.body, "1 Bread\nTea"));
  type("e!\n!");
  assert(shell::key(state, notes::left));
  type("s\n\n");
  assert(!std::strcmp(book.body, "1 Bread\nTeas!") && !std::strcmp(book.items[0].title, "Trip!"));
  type("\b");
  for (size_t i = 1; i < notes::capacity; ++i) type("nX\n\n\n\b");
  type("n");
  assert(book.count == notes::capacity && book.feedback && book.screen == Screen::list);
  tap(30, 288);
  assert(book.selected == 0);
  tap(192, 288);
  assert(book.selected == notes::perPage);
  tap(32, 80);
  tap(160, 290);
  assert(book.screen == Screen::confirmDelete);
  tap(30, 290);
  assert(book.screen == Screen::detail && book.count == notes::capacity);
  fixture::failWrites(true);
  type("d\n");
  assert(book.feedback && book.count == notes::capacity);
  fixture::failWrites(false);
  type("\n");
  assert(book.count == notes::capacity - 1);
  type("nNew\n");
  for (size_t i = 0; i < notes::bodyLimit; ++i) type("a");
  type("b");
  assert(book.feedback && std::strlen(book.body) == notes::bodyLimit);
  type("\n\n");
  assert(book.selected == notes::perPage && book.count == notes::capacity);
  type("\b\b");
  fixture::failReads(true);
  enter();
  assert(!book.available && !shell::key(state, 'n'));
  fixture::failReads(false);
  type("\b");
  const char broken[] = "invalid";
  assert(storage::write("note_v1_0", broken, sizeof(broken)));
  enter();
  assert(!book.available && !shell::key(state, 'n'));
}
