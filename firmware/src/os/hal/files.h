#pragma once

#include <stddef.h>
#include <stdint.h>

namespace records {
enum class Status { ok, missing, invalid, full, corrupt, unavailable, readOnly, conflict, io };

// An instance belongs to one storage owner. A staged file is private until
// publish atomically replaces the committed file on the same filesystem.
class Files {
 public:
  virtual ~Files() = default;
  virtual Status open(const char* name, bool writing, int& handle) = 0;
  virtual Status read(int handle, uint8_t* data, size_t size, size_t& received) = 0;
  virtual Status write(int handle, const uint8_t* data, size_t size) = 0;
  virtual Status close(int handle, bool sync) = 0;
  virtual void discard(const char* staged) = 0;
  virtual Status publish(const char* staged, const char* committed) = 0;
};

}
