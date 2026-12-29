#pragma once

#include "call_types.h"

namespace cellular {
bool validCall(const CallRecord& record);
void encodeCall(uint8_t (&bytes)[encodedCallSize], const CallRecord& record);
bool decodeCall(const uint8_t (&bytes)[encodedCallSize], CallRecord& record);

}
