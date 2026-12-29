#pragma once

#include "../shell/shell.h"
#include "../messages/sms_service.h"

namespace apps {
template<class Service, class Enabled, class Full>
bool updateCompose(shell::State& state, Service& smsService, Enabled messagesEnabled, Full full) {
  using messages::SendResult;
  if (state.page != shell::Page::composeMessage) return false;
  auto& form = state.compose;
  if (form.sendRequested) {
    form.sendRequested = false;
    if (state.demoContacts && state.sms.fromContact) {
      form.feedback = "Sample contact. SMS disabled.";
    } else if (state.contactsResult == contacts::LoadResult::error) {
      form.feedback = "Contacts unavailable";
    } else if (!state.preferences.cellularEnabled) {
      form.feedback = "Cellular is off";
    } else if (!messagesEnabled()) {
      form.feedback = state.historyResult == messages::LoadResult::error
                          ? "Message history unavailable" : "Settings > Cellular > SMS";
    } else if (!messages::validRecipient(form.recipient)) {
      form.feedback = "Enter a valid phone number";
    } else if (messages::septetCount(form.body) <= 0) {
      form.feedback = "Enter one GSM text message";
    } else if (!smsService.ready()) {
      form.feedback = "Cellular is not ready";
    } else if (full()) {
      form.feedback = "Message history is full";
    } else if (smsService.requestSend(form.recipient, form.body)) {
      form.sendGeneration = state.appGeneration;
      form.sending = true;
      form.feedback = "Sending";
    } else {
      form.feedback = "Could not save outgoing message";
    }
    return true;
  }
  if (!shell::acceptsComposeCompletion(state) || smsService.sendResult() == SendResult::pending) return false;
  form.sending = false;
  switch (smsService.sendResult()) {
    case SendResult::sent:
      shell::sentMessage(state);
      break;
    case SendResult::failed:
      form.feedback = "Send failed. Edit or retry.";
      form.retryRisk = false;
      break;
    default:
      form.feedback = smsService.sendResult() == SendResult::storeError
                          ? "History update failed" : "Send uncertain";
      form.mode = shell::ComposeMode::uncertain;
      form.confirm = false;
      form.retryRisk = true;
      break;
  }
  return true;
}
}
