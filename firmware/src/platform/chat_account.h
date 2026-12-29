#pragma once
#include "../online/http.h"
#include "../os/hal/blob_store.h"

// Preserve the original OpenAI records and USB protocol. The caller owns
// the private scratch buffer and wipes it after reading a key.
namespace internet_board {
namespace account {
using online::Provider;
using online::Usage;
using online::Model;

inline const char* keyName(Provider p) {
  return p == Provider::gemini ? "gem_key1" : "ai_key1";
}
inline const char* usageName(Provider p) {
  return p == Provider::gemini ? "gem_usage1" : "ai_usage1";
}
inline const char* protocol(Provider p) {
  return p == Provider::gemini ? "ATLAS-GEM1" : "ATLAS-KEY1";
}
inline Provider preferred() {
  Provider p = Provider::openai;
  size_t n = sizeof p;
  if (storage::read("ai_provider1", &p, n) != storage::ReadResult::ok ||
      n != sizeof p || p != Provider::gemini) return Provider::openai;
  return p;
}
inline bool readKey(Provider p, char (&key)[257]) {
  size_t n = sizeof key;
  return storage::read(keyName(p), key, n) == storage::ReadResult::ok &&
         n > 1 && n <= sizeof key && !key[n-1] && n == std::strlen(key)+1 && online::validKey(p, key);
}
inline bool importKey(Provider p, const char* line) {
  const char* prefix = protocol(p);
  const size_t len = std::strlen(prefix);
  if (std::strncmp(line, prefix, len) || line[len] != ' ') return false;
  const char* key = line + len + 1;
  return online::validKey(p, key) && storage::write(keyName(p), key, std::strlen(key)+1);
}
inline bool clearKey(Provider p) {
  return storage::write(keyName(p), "", 1);
}
inline bool saveUsage(Provider p, const Usage& value) {
  return storage::write(usageName(p), &value, sizeof value);
}
inline void load(Model& m, Provider p, char (&scratch)[257]) {
  m.provider = p;
  m.configured = readKey(p, scratch);
  m.usage = {};
  size_t n = sizeof m.usage;
  const auto rc = storage::read(usageName(p), &m.usage, n);
  m.usageError = rc != storage::ReadResult::missing && (rc != storage::ReadResult::ok || n != sizeof m.usage);
  if (m.usageError) m.usage = {};
}
inline bool select(Model& m, Provider p, char (&scratch)[257]) {
  if (!storage::write("ai_provider1", &p, sizeof p)) return false;
  load(m, p, scratch);
  return true;
}
}
}
