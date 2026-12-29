#include "blob_store.h"
#include <cstring>
#include <string>
#include <vector>

namespace {
hoststorage::PrivateFiles* provider = nullptr;
bool validKey(const char* key) {
  if (!key || !*key || std::strlen(key) > 15) return false;
  for (const char* p = key; *p; ++p)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
        (*p >= '0' && *p <= '9') || *p == '_')) return false;
  return true;
}
constexpr size_t maxBlob = 65536; // Above every existing legacy codec bound.
}
namespace hoststorage {
bool bindBlobFiles(PrivateFiles* files) {
  if (files && (provider || files->ready() != records::Status::ok)) return false;
  provider = files;
  return true;
}
}
namespace storage {
ReadResult read(const char* key, void* data, size_t& size) {
  if (!provider || !validKey(key) || !data || !size) return ReadResult::error;
  int h = -1;
  const std::string name = std::string(key) + ".blob";
  const auto opened = provider->open(name.c_str(), false, h);
  if (opened == records::Status::missing) return ReadResult::missing;
  if (opened != records::Status::ok) return ReadResult::error;
  // Preserve the caller buffer and length on every failed read.
  std::vector<uint8_t> bytes(size < maxBlob ? size : maxBlob);
  size_t received = 0, extra = 0;
  uint8_t tail = 0;
  const auto result = provider->read(h, bytes.data(), bytes.size(), received);
  const auto end = provider->read(h, &tail, 1, extra);
  const auto closed = provider->close(h, false);
  if (result != records::Status::ok || end != records::Status::ok || extra ||
      closed != records::Status::ok || !received) return ReadResult::error;
  std::memcpy(data, bytes.data(), received);
  size = received;
  return ReadResult::ok;
}
bool write(const char* key, const void* data, size_t size) {
  if (!provider || !validKey(key) || !data || !size || size > maxBlob) return false;
  const std::string name = std::string(key) + ".blob", stage = std::string(key) + ".tmp";
  int h = -1;
  if (provider->open(stage.c_str(), true, h) != records::Status::ok) return false;
  auto status = provider->write(h, static_cast<const uint8_t*>(data), size);
  const auto closed = provider->close(h, true);
  if (status == records::Status::ok) status = closed;
  if (status == records::Status::ok) status = provider->publish(stage.c_str(), name.c_str());
  provider->discard(stage.c_str());
  return status == records::Status::ok;
}
Capacity capacity() { return {}; } // No meaningful NVS entry count on POSIX.
}
