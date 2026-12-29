#pragma once
#include "conversation_index.h"
#include "../records/types.h"
#include "../os/hal/files.h"

namespace apps {
// The cooperative runtime owns one index and staging area per store binding.
// A navigation request reuses the index. Only mutations require reindexing.
template<class Store>
records::Status refreshHistory(shell::State& state, Store& store, messages::History& history,
                               uint32_t& storedCount, bool rebuild = true) {
  static ConversationIndex<Store::limit> index;
  static messages::Message window[shell::messagesPerPage];
  state.recordStore = true;
  const auto fail = [&](records::Status error) {
    state.historyResult = messages::LoadResult::error;
    state.sms.visible = 0;
    state.sms.request = shell::SmsRequest::none;
    if (state.page == shell::Page::conversation || state.page == shell::Page::messageDetail ||
        state.page == shell::Page::messageDelete)
      state.page = state.sms.fromContact ? shell::Page::contactDetail : shell::Page::app;
    if (state.page == shell::Page::composeMessage) state.compose.feedback = "Message history unavailable";
    return error;
  };
  if (rebuild || state.historyResult == messages::LoadResult::error) {
    index.clear();
    bool valid = true;
    uint32_t count = 0;
    const auto status = store.visit([&](const records::Entry<messages::Message>& entry) {
      valid &= index.add(entry.id, entry.value);
    }, &count);
    if (status != records::Status::ok) return fail(status);
    if (!valid) return fail(records::Status::corrupt);
    index.finish();
    storedCount = count;
  }
  uint8_t offsets[shell::messagesPerPage]{};
  index.project(state, offsets);
  auto& view = state.sms;
  if (state.page == shell::Page::composeMessage || !view.visible) return records::Status::ok;
  size_t read = 0, n = 0;
  const auto status = store.visit([&](const records::Entry<messages::Message>& entry) {
    for (size_t i = 0; i < view.visible; ++i) {
      if (offsets[i] == n && view.ids[i] == entry.id) {
        window[i] = entry.value;
        ++read;
      }
    }
    ++n;
  });
  if (status != records::Status::ok) return fail(status);
  if (read != view.visible) return fail(records::Status::corrupt);
  history.count = view.visible;
  for (size_t i = 0; i < view.visible; ++i) {
    history.entries[i] = window[i];
    view.slots[i] = i;
  }
  state.history = &history;
  return records::Status::ok;
}
}
