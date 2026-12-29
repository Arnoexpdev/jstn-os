#include "record_files.h"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
records::Status fromErrno(int error) {
  using records::Status;
  switch (error) {
    case ENOENT: return Status::missing;
    case ENOSPC: return Status::full;
    case ENODEV: case ENXIO: return Status::unavailable;
    case EROFS: case EACCES: return Status::readOnly;
    case EILSEQ: return Status::corrupt;
    default: return Status::io;
  }
}
}

namespace records {
bool LittleFsFiles::path(const char* name, char (&output)[96]) const {
  if (!mountPath_ || mountPath_[0] != '/') return false;
  const int length = std::snprintf(output, sizeof(output), "%s/%s", mountPath_, name);
  return length > 0 && static_cast<size_t>(length) < sizeof(output);
}

Status LittleFsFiles::open(const char* name, bool writing, int& handle) {
  char filename[96];
  if (!path(name, filename)) return Status::invalid;
  struct stat directory{};
  if (::stat(mountPath_, &directory) < 0 || !S_ISDIR(directory.st_mode)) {
    return Status::unavailable;
  }
  handle = ::open(filename, writing ? O_WRONLY | O_CREAT | O_TRUNC : O_RDONLY, 0600);
  return handle >= 0 ? Status::ok : fromErrno(errno);
}

Status LittleFsFiles::read(int handle, uint8_t* data, size_t size, size_t& received) {
  received = 0;
  while (received < size) {
    const auto count = ::read(handle, data + received, size - received);
    if (count == 0) break;
    if (count < 0) {
      if (errno == EINTR) continue;
      return fromErrno(errno);
    }
    received += static_cast<size_t>(count);
  }
  return Status::ok;
}

Status LittleFsFiles::write(int handle, const uint8_t* data, size_t size) {
  while (size > 0) {
    const auto count = ::write(handle, data, size);
    if (count == 0) return Status::io;
    if (count < 0) {
      if (errno == EINTR) continue;
      return fromErrno(errno);
    }
    data += count;
    size -= static_cast<size_t>(count);
  }
  return Status::ok;
}

Status LittleFsFiles::close(int handle, bool sync) {
  const auto status = sync && ::fsync(handle) < 0 ? fromErrno(errno) : Status::ok;
  if (::close(handle) < 0 && status == Status::ok) return fromErrno(errno);
  return status;
}

void LittleFsFiles::discard(const char* staged) {
  char filename[96];
  if (path(staged, filename)) std::remove(filename);
}

Status LittleFsFiles::publish(const char* staged, const char* committed) {
  char source[96], destination[96];
  if (!path(staged, source) || !path(committed, destination)) return Status::invalid;
  return std::rename(source, destination) == 0 ? Status::ok : fromErrno(errno);
}
}
