#include "fixture_storage.h"
#include "os/hal/blob_store.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {
std::map<std::string, std::vector<unsigned char>> blobs;
bool writeError = false;
bool readError = false;
}

namespace fixture {
void failWrites(bool fail) { writeError = fail; }
void failReads(bool fail) { readError = fail; }
void corruptContacts() { blobs["contacts_v1"] = {0xff}; }
size_t blobCount() { return blobs.size(); }
}

namespace storage {
ReadResult read(const char* key, void* data, size_t& size) {
  if (key == nullptr || data == nullptr || size == 0 || readError) return ReadResult::error;
  const auto found = blobs.find(key);
  if (found == blobs.end()) return ReadResult::missing;
  if (size < found->second.size()) return ReadResult::error;
  size = found->second.size();
  if (size != 0) std::memcpy(data, found->second.data(), size);
  return ReadResult::ok;
}
bool write(const char* key, const void* data, size_t size) {
  if (key == nullptr || data == nullptr || size == 0 || writeError) return false;
  const auto* bytes = static_cast<const unsigned char*>(data);
  blobs[key] = std::vector<unsigned char>(bytes, bytes + size);
  return true;
}
Capacity capacity() { return {}; }  // Physical NVS capacity is unavailable.
}
