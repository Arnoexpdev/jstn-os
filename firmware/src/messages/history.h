#pragma once

#include "codec.h"

namespace messages {
constexpr char storageKey[] = "sms_v1";

LoadResult load(History& history, const char* key = storageKey);
ChangeResult append(History& history, const Message& message, const char* key = storageKey);
ChangeResult setOutgoingStatus(History& history, size_t index, Status status,
                               const char* key = storageKey);
}
