#include "private_files.h"
#include <cerrno>
#include <climits>
#include <cstring>
#include <cstdio>
#include <fcntl.h>
#include <string>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using records::Status;
Status error(int e) {
  switch (e) {
    case ENOENT: return Status::missing;
    case ENOSPC: case EDQUOT: return Status::full;
    case EACCES: case EPERM: case EROFS: return Status::readOnly;
    case ELOOP: case ENOTDIR: case EINVAL: return Status::invalid;
    case ENODEV: case ENXIO: return Status::unavailable;
    default: return Status::io;
  }
}
bool nameValid(const char* name) {
  if (!name || !*name || *name == '.') return false;
  size_t n = 0;
  for (; name[n]; ++n) {
    const char c = name[n];
    if (n >= 63 || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) return false;
  }
  return true;
}
bool privateFile(const struct stat& s) {
  return S_ISREG(s.st_mode) && s.st_uid == geteuid() &&
      (s.st_mode & 07777) == 0600 && s.st_nlink == 1;
}
}
namespace hoststorage {
int PrivateFiles::fault(Operation op) { return faults_ ? faults_->before(op) : 0; }
PrivateFiles::PrivateFiles(const char* path, Faults* faults) : faults_(faults) {
  if (!path || path[0] != '/' || !path[1]) { ready_ = Status::invalid; return; }
  // Walk every component without following even ancestor symlinks.
  int fd = ::open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (fd < 0) { ready_ = error(errno); return; }
  std::string remaining(path + 1);
  while (!remaining.empty()) {
    const size_t slash = remaining.find('/');
    const std::string part = remaining.substr(0, slash);
    if (part.empty() || part == "." || part == "..") { ::close(fd); ready_ = Status::invalid; return; }
    const int next = ::openat(fd, part.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    const int saved = errno;
    ::close(fd);
    if (next < 0) { ready_ = error(saved); return; }
    fd = next;
    if (slash == std::string::npos) break;
    remaining.erase(0, slash + 1);
    if (remaining.empty()) { ::close(fd); ready_ = Status::invalid; return; }
  }
  struct stat s{};
  if (::fstat(fd, &s) < 0) ready_ = error(errno);
  else if (s.st_uid != geteuid() || (s.st_mode & 07777) != 0700) ready_ = Status::readOnly;
  else if (::flock(fd, LOCK_EX | LOCK_NB) < 0) ready_ = Status::conflict;
  else { root_ = fd; ready_ = Status::ok; return; }
  ::close(fd);
}
PrivateFiles::~PrivateFiles() {
  for (const auto& h : handles_) ::close(h.second.fd);
  if (root_ >= 0) ::close(root_);
}
Status PrivateFiles::check(const char* name, bool missingAllowed) {
  if (!nameValid(name)) return Status::invalid;
  if (ready_ != Status::ok) return ready_;
  struct stat s{};
  if (::fstatat(root_, name, &s, AT_SYMLINK_NOFOLLOW) < 0)
    return errno == ENOENT && missingAllowed ? Status::ok : error(errno);
  return privateFile(s) ? Status::ok : Status::invalid;
}
Status PrivateFiles::open(const char* name, bool writing, int& handle) {
  handle = -1;
  Status status = check(name, writing);
  if (status != Status::ok) return status;
  if (handles_.size() == 16 || next_ == INT_MAX) return Status::full;
  const int injected = fault(Operation::open);
  if (injected) return error(injected);
  const int fd = ::openat(root_, name, O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK |
      (writing ? O_WRONLY | O_CREAT : O_RDONLY), 0600);
  if (fd < 0) return error(errno);
  struct stat s{};
  if (::fstat(fd, &s) < 0) status = error(errno);
  else if (!privateFile(s)) status = Status::invalid;
  else if (writing && ::ftruncate(fd, 0) < 0) status = error(errno);
  if (status != Status::ok) { ::close(fd); return status; }
  handle = next_++;
  handles_.emplace(handle, Handle{fd, writing, name});
  return Status::ok;
}
Status PrivateFiles::read(int handle, uint8_t* data, size_t size, size_t& received) {
  received = 0;
  const auto h = handles_.find(handle);
  if (h == handles_.end() || h->second.writing || (!data && size)) return Status::invalid;
  while (received < size) {
    const int injected = fault(Operation::read);
    const auto n = injected ? (errno = injected, -1) : ::read(h->second.fd, data + received, size - received);
    if (n < 0) { if (errno == EINTR) continue; return error(errno); }
    if (!n) break;
    received += static_cast<size_t>(n);
  }
  return Status::ok;
}
Status PrivateFiles::write(int handle, const uint8_t* data, size_t size) {
  const auto h = handles_.find(handle);
  if (h == handles_.end() || !h->second.writing || (!data && size)) return Status::invalid;
  while (size) {
    const int injected = fault(Operation::write);
    const auto n = injected ? (errno = injected, -1) : ::write(h->second.fd, data, size);
    if (n < 0) { if (errno == EINTR) continue; return error(errno); }
    if (!n) return Status::io;
    data += n; size -= static_cast<size_t>(n);
  }
  return Status::ok;
}
Status PrivateFiles::close(int handle, bool sync) {
  const auto h = handles_.find(handle);
  if (h == handles_.end()) return Status::invalid;
  Status status = Status::ok;
  if (sync) {
    const int injected = fault(Operation::fileSync);
    if (injected || ::fsync(h->second.fd) < 0) status = error(injected ? injected : errno);
  }
  const int injected = fault(Operation::close);
  const int result = ::close(h->second.fd); // Never retry close, including EINTR.
  if (status == Status::ok && (injected || result < 0)) status = error(injected ? injected : errno);
  handles_.erase(h);
  return status;
}
void PrivateFiles::discard(const char* name) {
  if (check(name, false) == Status::ok) ::unlinkat(root_, name, 0);
}
Status PrivateFiles::publish(const char* staged, const char* committed) {
  Status status = check(staged, false);
  if (status != Status::ok) return status;
  status = check(committed, true);
  if (status != Status::ok) return status;
  if (!std::strcmp(staged, committed)) return Status::invalid;
  for (const auto& h : handles_)
    if (h.second.writing && (h.second.name == staged || h.second.name == committed))
      return Status::conflict;
  // Ensure file data is durable even if a caller used close(false).
  int handle = -1;
  status = open(staged, false, handle);
  if (status != Status::ok) return status;
  status = close(handle, true);
  if (status != Status::ok) return status;
  int injected = fault(Operation::rename);
  if (injected || ::renameat(root_, staged, root_, committed) < 0) return error(injected ? injected : errno);
  injected = fault(Operation::directorySync);
  if (injected || ::fsync(root_) < 0) return error(injected ? injected : errno);
  return Status::ok;
}
}
