#pragma once
#include "../../os/hal/files.h"
#include <map>
#include <string>

namespace hoststorage {
// Optional deterministic syscall fault seam. Zero permits the real operation;
// positive errno suppresses it. close is always executed before reporting a fault.
enum class Operation { open, read, write, fileSync, close, rename, directorySync };
struct Faults {
  virtual ~Faults() = default;
  virtual int before(Operation) = 0;
};
class PrivateFiles final : public records::Files {
 public:
  explicit PrivateFiles(const char* absoluteDirectory, Faults* faults = nullptr);
  ~PrivateFiles() override;
  PrivateFiles(const PrivateFiles&) = delete;
  PrivateFiles& operator=(const PrivateFiles&) = delete;
  records::Status ready() const { return ready_; }
  records::Status open(const char*, bool, int&) override;
  records::Status read(int, uint8_t*, size_t, size_t&) override;
  records::Status write(int, const uint8_t*, size_t) override;
  records::Status close(int, bool) override;
  void discard(const char*) override;
  records::Status publish(const char*, const char*) override;
 private:
  struct Handle { int fd; bool writing; std::string name; };
  int root_ = -1;
  int next_ = 0;
  records::Status ready_ = records::Status::unavailable;
  std::map<int, Handle> handles_;
  Faults* faults_;
  int fault(Operation operation);
  records::Status check(const char*, bool missingAllowed);
};
}
