#pragma once

#include "types.h"

namespace messages {
class SmsRecords {
 public:
  virtual ~SmsRecords() = default;
  virtual ChangeResult prepare(const Message& message, uint32_t& id) = 0;
  virtual ChangeResult resolve(uint32_t id, Status outcome) = 0;
  virtual ChangeResult receive(const Message& message, bool& duplicate) = 0;
};

}
