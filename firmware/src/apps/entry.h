#pragma once
#include "../shell/shell.h"

namespace apps {
template<class History, class Contacts, class Statistics>
void onEntry(shell::State& state, shell::Page previousPage, bool smsStorageReady,
             History refreshSmsHistory, Contacts loadContacts, Statistics collectStatistics) {
  if (smsStorageReady && state.sms.request != shell::SmsRequest::none) refreshSmsHistory();
  if (state.page == shell::Page::statistics && previousPage != state.page) collectStatistics();
  if (previousPage != shell::Page::home || state.page != shell::Page::app) return;
  if (state.selection == shell::contactsApp || state.selection == shell::messagesApp) {
    loadContacts();
  }
}
}
