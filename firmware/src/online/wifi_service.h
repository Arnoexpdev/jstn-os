#pragma once
#include "model.h"

namespace online {
namespace wifi {
// Owned by the connection service. Only a temporary, explicitly requested
// preview of the typed text can reach the painter.
class Draft {
  char bytes[maximum + 1]{};
  uint32_t revealedAt = 0;
  bool showing = false;
 public:
  const char* value() const { return bytes; }
  void clear() {
    volatile char* dst = bytes;
    for (unsigned i = 0; i < sizeof bytes; ++i) dst[i] = 0;
    showing = false;
  }
  void restore(Model& m, const char* typed) {
    clear();
    m.password.clear();
    const size_t length = std::strlen(typed);
    if (length > maximum) return;
    std::memcpy(bytes, typed, length);
    m.password.size = m.password.cursor = length;
  }
  bool update(Model& m, uint32_t now) {
    auto& f = m.password;
    if (m.screen != Screen::password) {
      if (showing || *bytes) clear();
      return false;
    }
    // Cancel and re-enter may be drained in the same input batch.
    if (!f.size && *bytes) clear();
    if (m.passwordKey == '\b' && f.cursor) {
      std::memmove(bytes + f.cursor-1, bytes + f.cursor, f.size - f.cursor + 1);
      --f.cursor;
      bytes[f.size--] = 0;
    } else if (m.passwordKey >= 32 && f.size < maximum) {
      std::memmove(bytes + f.cursor+1, bytes + f.cursor, f.size - f.cursor + 1);
      bytes[f.cursor++] = m.passwordKey;
      ++f.size;
    }
    if (f.visible) {
      if (!showing || m.passwordKey) revealedAt = now;
      if (now - revealedAt >= 12000) {
        f.hide();
        showing = false;
        return true;
      }
      std::memcpy(f.preview, bytes, sizeof bytes);
    }
    showing = f.visible;
    return false;
  }
};

// Saved entries reserve their slots before observations are merged. The
// strongest duplicate supplies the signal. A changed security class must
// never silently reuse a saved key or downgrade a secured network to open.
inline void observe(Model& m, const char* name, Security security, int rssi, bool saved) {
  if (!*name || std::strlen(name) > 32) return;
  for (const char* p = name; *p; ++p) if (uint8_t(*p) < 32 || uint8_t(*p) > 126) return;
  const int8_t level = rssi < 0 && rssi >= -127 ? int8_t(rssi) : 0;
  for (unsigned i = 0; i < m.networks; ++i) {
    auto& n = m.network[i];
    if (std::strcmp(n.name, name)) continue;
    if (n.security != security) n.security = Security::unsupported;
    if (level && (!n.rssi || level > n.rssi)) n.rssi = level;
    return;
  }
  if (m.networks == maxNetworks) return;
  auto& n = m.network[m.networks++];
  std::strcpy(n.name, name);
  n.security = security;
  n.saved = saved;
  n.rssi = level;
}

inline int priority(const Model& m, const Network& n) {
  if (m.wifiConnected && !std::strcmp(n.name, m.connected)) return 500;
  if (!n.rssi) return 0;
  return (n.saved ? 300 : 150) + n.rssi;
}
inline void order(Model& m) {
  for (unsigned i = 1; i < m.networks; ++i) {
    const auto n = m.network[i];
    unsigned pos = i;
    while (pos && priority(m, n) > priority(m, m.network[pos-1])) {
      m.network[pos] = m.network[pos-1];
      --pos;
    }
    m.network[pos] = n;
  }
  if (m.screen == Screen::wifi) m.focus = 1; // First result, or Rescan if empty.
}
}
}
