#pragma once

#include "../../../os/hal/files.h"

namespace records {
// Uses an explicitly mounted LittleFS VFS path. Opening a Store never
// registers, formats, or grows a partition.
class LittleFsFiles final : public Files {
 public:
  explicit LittleFsFiles(const char* mountPath) : mountPath_(mountPath) {}
  Status open(const char* name, bool writing, int& handle) override;
  Status read(int handle, uint8_t* data, size_t size, size_t& received) override;
  Status write(int handle, const uint8_t* data, size_t size) override;
  Status close(int handle, bool sync) override;
  void discard(const char* staged) override;
  Status publish(const char* staged, const char* committed) override;

 private:
  bool path(const char* name, char (&output)[96]) const;
  const char* mountPath_;
};
}
