#pragma once
#include "wifi.h"
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace online {
constexpr unsigned maxChats = 5, maxPrompt = 320;
constexpr unsigned columns = 35, rows = 12;
enum class Route { offline, wifi, mobile };
enum class Provider : uint8_t { openai = 0, gemini = 1 };
inline const char* providerName(Provider p) {
  return p == Provider::gemini ? "Gemini" : "OpenAI";
}
enum class Screen { none, chat, recent, confirm, wifi, network, forget, password, data, apn, ai, providers, limits, importKey, clearKey };
enum class Action { none, list, open, remove, send, cancel, previous, next, toggleWifi, scan, join, cancelJoin, forget,
                    toggleData, saveApn, selectProvider, importKey, clearKey };
constexpr int providerY = 77, aiActionY = 199, aiStep = 36;
constexpr int optionY = 82, optionHeight = 52, optionStep = 60;
struct Totals {
  uint64_t requests = 0, input = 0, output = 0, cached = 0, writes = 0;
};
struct Usage {
  Totals month, all;
  uint32_t period = 0;
};
struct Limits {
  char requests[16]{}, tokens[16]{}, requestMax[16]{}, tokenMax[16]{};
  char resetRequests[24]{}, resetTokens[24]{};
};
struct Recent {
  uint32_t sequence = 0;
  unsigned slot = 0;
  char title[26]{};
};

// Only the visible page crosses the panel boundary. The board keeps saved
// credentials and the private draft. A password edit sends one key per tick.
struct Model {
  bool enabled = false, wifiOn = false, wifiConnected = false, dataOn = false;
  bool cellular = false, registered = false, mobileUp = false, busy = false;
  bool configured = false, scanning = false;
  Provider provider = Provider::openai;
  bool fromChat = false;
  bool usageError = false, historyError = false, reading = false;
  Screen screen = Screen::none;
  Action pending = Action::none;
  const char* notice = nullptr;
  char connecting[33]{};
  wifi::Field password;
  const char* linkStatus = nullptr;
  unsigned focus = 0, count = 0, networks = 0, editing = 0;
  unsigned page = 0, pages = 0;
  char draft[maxPrompt + 1]{}, lines[rows][columns + 1]{};
  bool heading[rows]{};
  char apn[64]{}, entry[64]{}, connected[33]{};
  char passwordKey = 0;
  Recent recent[maxChats];
  Network network[maxNetworks];
  Usage usage;
  Limits limits;

  Route route() const {
    if (wifiOn && wifiConnected) return Route::wifi;
    return dataOn && cellular && registered ? Route::mobile : Route::offline;
  }
  void go(Screen next) {
    if (screen == Screen::password) password.clear();
    screen = next;
    notice = nullptr;
    focus = 0;
    reading = false;
    passwordKey = 0;
  }
  bool wifiPage() const {
    return screen == Screen::wifi || screen == Screen::network ||
           screen == Screen::password || screen == Screen::forget;
  }
  bool current(unsigned i) const {
    return wifiConnected && !std::strcmp(network[i].name, connected);
  }
  unsigned firstNetwork() const {
    return focus && focus <= networks ? (focus - 1) / wifi::perPage * wifi::perPage : 0;
  }
  void networkList() {
    go(Screen::wifi);
    if (editing < networks) focus = editing + 1;
  }
  bool active() const { return screen != Screen::none; }
  bool modal() const { return screen == Screen::confirm || screen == Screen::clearKey || screen == Screen::providers ||
                               screen == Screen::importKey || screen == Screen::password ||
                               screen == Screen::forget; }
  bool waiting() const { return pending != Action::none || passwordKey; }
};
inline const char* linkName(Route route) {
  return route == Route::wifi ? "Wi-Fi" : route == Route::mobile ? "LTE" : "Offline";
}
inline bool validApn(const char* text) {
  for (; *text; ++text) {
    if (!((*text >= 'a' && *text <= 'z') || (*text >= 'A' && *text <= 'Z') ||
        (*text >= '0' && *text <= '9') || *text == '.' || *text == '-')) return false;
  }
  return true;
}
inline void fresh(Model& m) {
  m.go(Screen::chat);
  m.draft[0] = 0;
  m.page = m.pages = 0;
  m.pending = Action::list;
}
inline void providers(Model& m) {
  m.fromChat = m.screen == Screen::chat;
  m.go(Screen::providers);
  m.focus = unsigned(m.provider);
}
inline bool back(Model& m) {
  switch (m.screen) {
    case Screen::chat:
      if (m.busy) { m.pending = Action::cancel; return true; }
      m.draft[0] = 0;
      m.pages = 0;
      m.go(Screen::none);
      return false;
    case Screen::confirm: m.go(Screen::recent); break;
    case Screen::recent: m.go(Screen::chat); break;
    case Screen::password:
      if (m.password.symbols) { m.password.symbols = false; break; }
      if (m.network[m.editing].saved) { m.go(Screen::network); break; }
      m.networkList();
      break;
    case Screen::network: m.networkList(); break;
    case Screen::forget: m.go(Screen::network); break;
    case Screen::apn: m.go(Screen::data); break;
    case Screen::providers: m.go(m.fromChat ? Screen::chat : Screen::ai); break;
    case Screen::limits: case Screen::importKey: case Screen::clearKey: m.go(Screen::ai); break;
    default: m.go(Screen::none); break;
  }
  return true;
}
enum class NetworkOption { back, connect, edit, forget };
inline unsigned networkOptions(const Model& m, NetworkOption (&items)[3]) {
  const auto& n = m.network[m.editing];
  const bool supported = n.security != Security::unsupported;
  unsigned count = 0;
  items[count++] = m.current(m.editing) || !supported ? NetworkOption::back : NetworkOption::connect;
  if (n.saved && n.security == Security::personal) items[count++] = NetworkOption::edit;
  if (n.saved) items[count++] = NetworkOption::forget;
  return count;
}
inline unsigned choices(const Model& m) {
  switch (m.screen) {
    case Screen::recent: return m.count + 1;
    case Screen::wifi: return !m.wifiOn || m.scanning ? 1 : *m.connecting ? 2 : m.networks + 2;
    case Screen::network: {
      NetworkOption options[3];
      return networkOptions(m, options);
    }
    case Screen::forget: return 2;
    case Screen::ai: return m.configured ? 4 : 3;
    case Screen::providers: return 2;
    case Screen::data: case Screen::confirm: case Screen::clearKey: return 2;
    default: return 0;
  }
}
inline bool activate(Model& m, unsigned i, bool secondary = false) {
  if (i >= choices(m) || m.waiting()) return false;
  m.focus = i;
  switch (m.screen) {
    case Screen::recent:
      if (!i) fresh(m);
      else {
        m.editing = i - 1;
        if (secondary) m.go(Screen::confirm);
        else m.pending = Action::open;
      }
      break;
    case Screen::confirm:
      if (i) m.pending = Action::remove;
      else m.go(Screen::recent);
      break;
    case Screen::wifi:
      if (!i) { m.pending = Action::toggleWifi; break; }
      if (*m.connecting) { m.pending = Action::cancelJoin; break; }
      if (i > m.networks) { m.pending = Action::scan; break; }
      m.editing = i - 1;
      if (!m.network[m.editing].saved && !m.current(m.editing) &&
          m.network[m.editing].security == Security::personal) m.go(Screen::password);
      else m.go(Screen::network);
      break;
    case Screen::network: {
      NetworkOption options[3];
      networkOptions(m, options);
      switch (options[i]) {
        case NetworkOption::back: m.networkList(); break;
        case NetworkOption::connect: m.pending = Action::join; break;
        case NetworkOption::edit: m.go(Screen::password); break;
        case NetworkOption::forget: m.go(Screen::forget); break;
      }
      break;
    }
    case Screen::forget:
      if (i) m.pending = Action::forget;
      else m.go(Screen::network);
      break;
    case Screen::data:
      if (!i) m.pending = Action::toggleData;
      else { m.go(Screen::apn); std::strcpy(m.entry, m.apn); }
      break;
    case Screen::ai:
      if (i == 0) providers(m);
      if (i == 1) m.go(Screen::limits);
      if (i == 2) { m.go(Screen::importKey); m.pending = Action::importKey; }
      if (i == 3) m.go(Screen::clearKey);
      break;
    case Screen::providers:
      if (i == unsigned(m.provider)) return back(m);
      m.pending = Action::selectProvider;
      break;
    case Screen::clearKey:
      if (i) m.pending = Action::clearKey;
      else m.go(Screen::ai);
      break;
    default: return false;
  }
  return true;
}
inline bool key(Model& m, char k) {
  if (m.waiting()) return false;
  if (m.screen == Screen::chat && m.busy) {
    if (k != 27 && k != '\b') return false;
    m.pending = Action::cancel;
    return true;
  }
  if (m.screen == Screen::chat && !*m.draft && m.pages > 1) {
    if (k == '\n' || (m.reading && k == '\b')) { m.reading = !m.reading; return true; }
    if (m.reading && (k == 'w' || k == 's')) {
      m.pending = k == 'w' ? Action::previous : Action::next;
      return true;
    }
    m.reading = false;
  }
  if (m.screen == Screen::password) {
    auto& field = m.password;
    if (k == '\n') {
      if (!field.valid()) m.notice = "Use at least 8 characters";
      else { field.hide(); m.pending = Action::join; }
      return true;
    }
    if (k == '\b') {
      if (!field.cursor) return field.size != 0;
    } else {
      if (k < 32 || k > 126) return false;
      if (field.size == wifi::maximum) { m.notice = "Maximum 63 characters"; return true; }
      if (field.caps && k >= 'a' && k <= 'z') k -= 32;
    }
    m.notice = nullptr;
    m.passwordKey = k;
    return true;
  }
  if (m.screen == Screen::chat || m.screen == Screen::apn) {
    const bool chat = m.screen == Screen::chat;
    char* buf = chat ? m.draft : m.entry;
    const size_t n = std::strlen(buf);
    if (k == '\n') {
      if (chat && !buf[std::strspn(buf, " ")]) return false;
      m.pending = chat ? Action::send : Action::saveApn;
    } else if (k == '\b' && n) buf[n - 1] = 0;
    else if (k >= 32 && k <= 126 && n < (chat ? maxPrompt : sizeof(m.entry) - 1)) {
      buf[n] = k;
      buf[n + 1] = 0;
    } else return false;
    m.notice = nullptr;
    return true;
  }
  if (m.screen == Screen::wifi && m.wifiOn && !m.scanning && !*m.connecting && k == 'r')
    return activate(m, m.networks + 1);
  unsigned n = choices(m);
  if (!n) return false;
  if (k == '\n') return activate(m, m.focus);
  if (k == 'd' && m.focus && m.screen == Screen::recent)
    return activate(m, m.focus, true);
  if (k != 'w' && k != 's') return false;
  m.focus = (m.focus + (k == 'w' ? n - 1 : 1)) % n;
  return true;
}
inline bool pageNetworks(Model& m, bool next) {
  if (m.screen != Screen::wifi || !m.wifiOn || m.scanning || *m.connecting || m.waiting()) return false;
  const unsigned start = m.firstNetwork();
  if (next ? start + wifi::perPage >= m.networks : !start) return false;
  m.focus = 1 + (next ? start + wifi::perPage : start - wifi::perPage);
  return true;
}
inline bool tap(Model& m, int x, int y) {
  if (m.waiting() || x < 8 || x >= 232) return false;
  const auto hit = [y](int top) { return y >= top && y < top + 32; };
  switch (m.screen) {
    case Screen::chat:
      if (hit(36) && x >= 82 && x < 150 && !m.busy) { providers(m); return true; }
      if (y >= 36 && y < 70 && x >= 158 && !m.busy) { m.go(Screen::recent); return true; }
      if (hit(278) && x >= 162) return (m.busy || *m.draft) && key(m, m.busy ? 27 : '\n');
      if (hit(278) && !m.busy && x < 104) {
        m.pending = x < 56 ? Action::previous : Action::next;
        return true;
      }
      return false;
    case Screen::recent:
      if (y < 77 || (y - 77) % 38 >= 32) return false;
      return activate(m, (y - 77) / 38, x >= 188);
    case Screen::wifi:
      if (wifi::hit(x, y, 160, 35, 68, 36)) return activate(m, 0);
      if (!m.wifiOn || m.scanning) return false;
      if (*m.connecting) return wifi::hit(x, y, 12, wifi::footerY, 216, 34) && activate(m, 1);
      if (wifi::hit(x, y, 12, wifi::listY, 216, wifi::pitch * wifi::perPage)) {
        const unsigned i = m.firstNetwork() + (y - wifi::listY) / wifi::pitch;
        return i < m.networks && activate(m, i + 1);
      }
      if (wifi::hit(x, y, 12, wifi::footerY, 80, 34)) return activate(m, m.networks + 1);
      if (wifi::hit(x, y, 111, wifi::footerY, 36, 34)) return pageNetworks(m, false);
      return wifi::hit(x, y, 192, wifi::footerY, 36, 34) && pageNetworks(m, true);
    case Screen::network:
      for (unsigned i = 0; i < choices(m); ++i)
        if (wifi::hit(x, y, 12, wifi::actionY + 41*i, 216, 35)) return activate(m, i);
      return false;
    case Screen::forget:
      if (wifi::hit(x, y, 12, wifi::footerY, 94, 34)) return activate(m, 0);
      return wifi::hit(x, y, 114, wifi::footerY, 114, 34) && activate(m, 1);
    case Screen::password: {
      auto& f = m.password;
      if (wifi::hit(x, y, 158, 101, 70, 32)) {
        if (f.visible) f.hide();
        else f.visible = true;
        return true;
      }
      if (wifi::hit(x, y, 12, wifi::fieldY, 216, 42)) { f.place(x, y); return true; }
      if (f.symbols) {
        if (wifi::hit(x, y, 12, wifi::padY, 216, 72))
          return key(m, wifi::extraSymbols[(y - wifi::padY) / 36 * 8 + (x - 12) / 27]);
      } else {
        if (wifi::hit(x, y, 12, wifi::toolsY, 100, 36)) { f.caps = !f.caps; return true; }
        if (wifi::hit(x, y, 120, wifi::toolsY, 108, 36)) { f.symbols = true; return true; }
      }
      if (wifi::hit(x, y, 12, wifi::footerY, 94, 34)) return back(m);
      return wifi::hit(x, y, 114, wifi::footerY, 114, 34) && key(m, '\n');
    }
    case Screen::apn: return hit(278) && key(m, '\n');
    case Screen::data: return hit(80) ? activate(m, 0) : hit(120) && activate(m, 1);
    case Screen::ai:
      if (hit(providerY)) return activate(m, 0);
      for (unsigned i = 0; i < 3; ++i) if (hit(aiActionY + i * aiStep)) return activate(m, i + 1);
      return false;
    case Screen::providers:
      for (unsigned i = 0; i < choices(m); ++i)
        if (wifi::hit(x,y,12,optionY + i*optionStep,216,optionHeight)) return activate(m,i);
      return false;
    case Screen::confirm: case Screen::clearKey:
      return hit(184) ? activate(m, 0) : hit(224) && activate(m, 1);
    default: return false;
  }
}
}
