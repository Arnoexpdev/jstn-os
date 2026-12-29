#pragma once

#include "../os/hal/files.h"

namespace records {
namespace detail {
class File {
 public:
  explicit File(Files& files) : files_(files) {}
  ~File() {
    close(false);
    if (staged_) files_.discard(staged_);
  }
  File(const File&) = delete;
  File& operator=(const File&) = delete;

  Status open(const char* name, bool writing = false) {
    const auto status = files_.open(name, writing, handle_);
    if (status == Status::ok && writing) staged_ = name;
    return status;
  }

  void published() { staged_ = nullptr; }

  Status read(uint8_t* data, size_t size) {
    size_t received = 0;
    const Status status = files_.read(handle_, data, size, received);
    if (status != Status::ok) return status;
    return received == size ? Status::ok : Status::corrupt;
  }

  Status end() {
    uint8_t byte;
    size_t received = 0;
    const Status status = files_.read(handle_, &byte, 1, received);
    if (status != Status::ok) return status;
    return received == 0 ? Status::ok : Status::corrupt;
  }

  Status write(const uint8_t* data, size_t size) {
    return files_.write(handle_, data, size);
  }

  Status close(bool sync) {
    if (handle_ < 0) return Status::ok;
    const int handle = handle_;
    handle_ = -1;
    return files_.close(handle, sync);
  }

 private:
  Files& files_;
  int handle_ = -1;
  const char* staged_ = nullptr;
};


}
}
