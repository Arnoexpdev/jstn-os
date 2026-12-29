#include "records/codecs.h"
#include "records/tombstones.h"
#include "contacts/codec.h"
#include "messages/codec.h"
#include "cellular/call_codec.h"

#include <cassert>
#include <cstring>
#include <iomanip>
#include <iostream>

namespace {
template <size_t Size>
void show(const char* label, const uint8_t (&bytes)[Size]) {
  std::cout << label << ' ';
  for (auto byte : bytes) std::cout << std::hex << std::setfill('0') << std::setw(2) << unsigned(byte);
  std::cout << '\n';
}
}
int main() {
  static_assert(contacts::maxEntries == 32 && messages::maxEntries == 12, "Legacy limits");
  static_assert(records::detail::Contacts::limit == 128 && records::detail::Messages::limit == 256 &&
                records::detail::Calls::limit == 128 && records::Tombstones::limit == 64, "Record limits");
  contacts::Contact contact;
  contact.id = 7;
  std::strcpy(contact.name, "Ada Example");
  std::strcpy(contact.number, "+12025550101");
  assert(contacts::validFields(contact));
  uint8_t contactBytes[records::detail::Contacts::payloadSize]{};
  records::detail::Contacts::encode(contactBytes, contact);
  records::Entry<contacts::Contact> contactDecoded;
  contactDecoded.id = 7;
  assert(records::detail::Contacts::decode(contactBytes, contactDecoded));
  assert(contactDecoded.value.id == 7 && std::strcmp(contactDecoded.value.name, contact.name) == 0);
  show("bounded_contact", contactBytes);
  std::strcpy(contact.name, "   ");
  assert(!contacts::validFields(contact));

  messages::Message message;
  std::strcpy(message.address, "+12025550101");
  std::strcpy(message.body, "Fixture \xE2\x9C\x93");
  message.unixSeconds = 1797256800;
  message.deliveryId = 0x0102030405060708ULL;
  message.unread = true;
  assert(messages::validMessage(message));
  uint8_t legacy[messages::encodedMessageSize];
  messages::encodeMessage(legacy, message);
  messages::Message decoded;
  assert(messages::decodeMessage(legacy, decoded));
  assert(!decoded.unread && decoded.deliveryId == message.deliveryId && decoded.unixSeconds == message.unixSeconds);
  assert(std::strcmp(decoded.body, message.body) == 0);
  show("legacy_message", legacy);
  uint8_t bounded[records::detail::Messages::payloadSize]{};
  records::detail::Messages::encode(bounded, message);
  records::Entry<messages::Message> record;
  assert(records::detail::Messages::decode(bounded, record) && record.value.unread);
  show("bounded_message", bounded);
  message.direction = messages::Direction::outgoing;
  message.status = messages::Status::uncertain;
  assert(!records::detail::Messages::valid(message));
  message.unread = false;
  assert(records::detail::Messages::valid(message));
  std::strcpy(message.body, "\xED\xA0\x80");
  assert(!messages::validMessage(message));
  legacy[1] = 0xff;
  assert(!messages::decodeMessage(legacy, decoded));

  cellular::CallRecord call;
  std::strcpy(call.address, "+12025550101");
  call.unixStart = 1797256800;
  call.unixEnd = call.unixStart + 65;
  call.durationSeconds = 65;
  call.direction = cellular::CallDirection::incoming;
  call.outcome = cellular::CallOutcome::completed;
  assert(cellular::validCall(call));
  uint8_t calls[cellular::encodedCallSize];
  cellular::encodeCall(calls, call);
  cellular::CallRecord callDecoded;
  assert(cellular::decodeCall(calls, callDecoded));
  assert(callDecoded.durationSeconds == 65 && callDecoded.unixEnd == call.unixEnd);
  show("call", calls);
  call.unixEnd = call.unixStart - 1;
  assert(!cellular::validCall(call));
}
