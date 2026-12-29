#include "shell.h"

namespace shell {
contacts::ChangeResult applyContactAction(State& state, const char* key) {
  using contacts::ChangeResult;
  const auto action = state.contactAction;
  state.contactAction = ContactAction::none;
  auto& book = state.contactBook;
  const auto& form = state.contactForm;
  ChangeResult result = ChangeResult::missing;
  if (action == ContactAction::save && state.page == Page::contactForm) {
    result = form.id == 0 ? contacts::insert(book, form.name, form.number, key)
                          : contacts::update(book, form.id, form.name, form.number, key);
    if (result == ChangeResult::saved) {
      if (form.id == 0) {
        state.contactSelection = book.count - 1;
      }
      state.page = Page::contactDetail;
      state.contactForm = {};
    }
  } else if (action == ContactAction::remove && state.page == Page::contactDelete &&
             state.contactSelection < book.count) {
    result = contacts::remove(book, book.entries[state.contactSelection].id, key);
    if (result == ChangeResult::saved) {
      if (state.contactSelection >= book.count) {
        state.contactSelection = book.count == 0 ? 0 : book.count - 1;
      }
      state.page = Page::app;
    }
  }

  switch (result) {
    case ChangeResult::saved:
      state.contactMessage = nullptr;
      state.contactsResult = book.count == 0 ? contacts::LoadResult::empty
                                             : contacts::LoadResult::ready;
      break;
    case ChangeResult::invalid: state.contactMessage = "Check name and number"; break;
    case ChangeResult::duplicate: state.contactMessage = "Number already saved"; break;
    case ChangeResult::full: state.contactMessage = "Contact book is full"; break;
    case ChangeResult::missing: state.contactMessage = "Contact unavailable"; break;
    case ChangeResult::writeFailed:
      state.contactMessage = action == ContactAction::remove ? "Delete failed. Contact kept."
                                                            : "Save failed. Draft kept.";
      break;
  }
  return result;
}
}
