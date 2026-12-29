#ifdef ATLAS_MAPS_DEVICE
#include "chat_transport.h"
#include "chat_account.h"
#include "../online/wifi_service.h"
#include "../os/hal/blob_store.h"
#include "cellular_board.h"
#include "../shell/shell.h"
#include "console.h"
#include <esp_heap_caps.h>
#include <sys/time.h>
#include <new>

namespace internet_board {
using namespace online;
namespace {
template<class T>
bool load(const char* key, T& value) {
  size_t n = sizeof value;
  const auto rc = storage::read(key, &value, n);
  return rc == storage::ReadResult::missing || (rc == storage::ReadResult::ok && n == sizeof value);
}
struct Saved { char name[33]{}, password[64]{}; };
struct WifiBook { Saved entries[4]; };
struct Config {
  uint8_t data = 0;
  char apn[64]{};
  uint8_t resetApn = 0; // set only when explicitly clearing a manual override
};

class Device final : public Port {
  Transfer transfer;
  shell::State& screen;
  bool running = false, armed = false, joining = false, saveJoin = false;
  uint32_t importAt = 0, lastReady = 0, attempted = 0, retry = 0;
  unsigned received = 0, autoIndex = 0;
  char incoming[280]{};
  wifi::Draft password;
  bool typed = false;
  Saved candidate;
  WifiBook book;
  Config config;

  static void wipe(void* data, size_t n) { mbedtls_platform_zeroize(data, n); }
  void endImport(Model& m, const char* notice) {
    armed = false;
    received = 0;
    wipe(incoming, sizeof incoming);
    if (m.screen == Screen::importKey) { m.go(Screen::ai); m.notice = notice; }
  }
  bool usb(Model& m, Action action, uint32_t now) {
    if (action == Action::clearKey) {
      m.go(Screen::ai);
      if (account::clearKey(m.provider)) m.configured = false;
      else m.notice = "Key removal failed";
    }
    if (armed && (m.screen != Screen::importKey || now - importAt >= 60000 || screen.phone.controlsCall())) {
      endImport(m, "USB import cancelled");
      return true;
    }
    if (action == Action::importKey && m.screen == Screen::importKey) {
      for (int i = 0; i < 512 && Serial.available() > 0; ++i) Serial.read();
      armed = true;
      importAt = now;
      lastReady = now-1000;
      received = 0;
    }
    if (!armed) return false;
    if (!received && now-lastReady >= 750) {
      atlasConsole().print(account::protocol(m.provider));
      atlasConsole().println(" READY");
      lastReady = now;
    }
    for (int i = 0; i < 64 && Serial.available(); ++i) {
      int ch = Serial.read();
      if (ch == '\n') {
        const bool ok = account::importKey(m.provider, incoming);
        if (ok) m.configured = true;
        atlasConsole().print(account::protocol(m.provider));
        atlasConsole().println(ok ? " OK" : " ERROR");
        endImport(m, ok ? "Key saved" : "USB import failed");
        return true;
      }
      if (ch < 32 || ch > 126 || received >= sizeof(incoming)-1) {
        endImport(m, "Invalid USB input");
        return true;
      }
      incoming[received++] = char(ch);
    }
    return false;
  }

  int saved(const char* name) const {
    for (int i = 0; i < 4; ++i) if (*name && !std::strcmp(book.entries[i].name, name)) return i;
    return -1;
  }
  static Security security(wifi_auth_mode_t mode) {
    switch (mode) {
      case WIFI_AUTH_OPEN: return Security::open;
      case WIFI_AUTH_WPA2_PSK: case WIFI_AUTH_WPA_WPA2_PSK:
      case WIFI_AUTH_WPA3_PSK: case WIFI_AUTH_WPA2_WPA3_PSK: return Security::personal;
      default: return Security::unsupported;
    }
  }
  void fill(Model& m, int count) {
    m.networks = 0;
    for (const auto& s : book.entries)
      wifi::observe(m, s.name, *s.password ? Security::personal : Security::open, 0, true);
    for (int i = 0; i < count && i < 256; ++i)
      wifi::observe(m, WiFi.SSID(i).c_str(), security(WiFi.encryptionType(i)), WiFi.RSSI(i), false);
    WiFi.scanDelete();
    wifi::order(m);
  }
  bool updateBook(const char* name, const Saved* addition) {
    WifiBook next{};
    unsigned n = 0;
    if (addition) next.entries[n++] = *addition;
    for (const auto& e : book.entries)
      if (*e.name && std::strcmp(e.name, name) && n < 4) next.entries[n++] = e;
    const bool ok = storage::write("wifi_saved1", &next, sizeof next);
    if (ok) book = next;
    wipe(&next, sizeof next);
    return ok;
  }
  void beginJoin(Model& m, const Saved& s, uint32_t now, bool manual) {
    WiFi.disconnect(false, false);
    WiFi.setMinSecurity(*s.password ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN);
    WiFi.begin(s.name, *s.password ? s.password : nullptr);
    candidate = s;
    joining = true;
    saveJoin = manual;
    attempted = now;
    std::strcpy(m.connecting, s.name);
    if (m.screen == Screen::wifi) m.focus = 1;
    m.connected[0] = 0;
    m.wifiConnected = false;
  }
  bool wireless(Model& m, Action action, uint32_t now, bool suspended) {
    if (!m.wifiOn || suspended) {
      const bool changed = m.scanning || m.wifiConnected || joining || m.networks;
      if (m.scanning) { WiFi.scanDelete(); m.scanning = false; }
      joining = m.wifiConnected = false;
      m.connecting[0] = m.connected[0] = 0;
      m.networks = 0;
      if (m.wifiPage()) {
        if (m.screen != Screen::wifi) m.go(Screen::wifi);
        m.focus = 0;
      }
      retry = now;
      if (*candidate.name) wipe(&candidate, sizeof candidate);
      if (*password.value()) password.clear();
      typed = false;
      return changed;
    }
    if (m.screen != Screen::wifi) typed = false;
    const bool masked = password.update(m, now);
    if (action == Action::scan && joining) {
      m.focus = 1;
      return true;
    }
    if (action == Action::cancelJoin && joining) {
      WiFi.disconnect(false, false);
      joining = false;
      m.connecting[0] = 0;
      wipe(&candidate, sizeof candidate);
      retry = now + 10000;
      m.notice = "Connection cancelled";
      m.focus = 1;
      return true;
    }
    if (action == Action::scan && !m.scanning && !joining) {
      m.notice = nullptr;
      m.scanning = true;
      m.focus = m.networks = 0;
      WiFi.scanNetworks(true);
    }
    if (m.scanning) {
      const int count = WiFi.scanComplete();
      if (count == WIFI_SCAN_RUNNING) return false;
      fill(m, count);
      m.scanning = false;
      if (m.screen == Screen::wifi && count < 0) m.notice = "Scan failed. Try again.";
      return true;
    }
    if (action == Action::forget && m.editing < m.networks) {
      auto& n = m.network[m.editing];
      if (!updateBook(n.name, nullptr)) { m.notice = "Could not forget network"; return true; }
      if (m.current(m.editing)) {
        WiFi.disconnect(false, true);
        m.wifiConnected = false;
        m.connected[0] = 0;
      }
      n.saved = false;
      if (!n.rssi) {
        --m.networks;
        for (unsigned i = m.editing; i < m.networks; ++i) m.network[i] = m.network[i+1];
      }
      m.go(Screen::wifi);
      wifi::order(m);
      m.notice = "Network forgotten";
      return true;
    }
    if (action == Action::join && m.editing < m.networks) {
      const auto& net = m.network[m.editing];
      const int i = saved(net.name);
      Saved target;
      if (net.security == Security::unsupported) { m.notice = "Unsupported security"; return true; }
      if (i >= 0 && m.screen != Screen::password) target = book.entries[i];
      else {
        if (net.security == Security::personal && !m.password.valid()) {
          m.notice = "Use 8 to 63 characters";
          return true;
        }
        std::strcpy(target.name, net.name);
        if (net.security == Security::personal) std::strcpy(target.password, password.value());
      }
      typed = m.screen == Screen::password;
      password.clear();
      m.networkList();
      beginJoin(m, target, now, true);
      wipe(&target, sizeof target);
      return true;
    }
    bool connected = WiFi.status() == WL_CONNECTED && uint32_t(WiFi.localIP()) != 0;
    if (connected && joining && WiFi.SSID() != candidate.name) connected = false;
    if (connected && !m.wifiConnected) {
      if (joining && saveJoin) {
        if (updateBook(candidate.name, &candidate)) {
          for (unsigned i = 0; i < m.networks; ++i)
            m.network[i].saved = saved(m.network[i].name) >= 0;
        } else if (m.screen == Screen::wifi) m.notice = "Connected. Could not save.";
      }
      std::snprintf(m.connected, sizeof m.connected, "%s", WiFi.SSID().c_str());
      m.wifiConnected = true;
      m.connecting[0] = 0;
      if (m.screen == Screen::wifi) {
        wifi::order(m);
        if (!m.networks) m.pending = Action::scan;
      }
      joining = false;
      wipe(&candidate, sizeof candidate);
      configTime(0, 0, "time.cloudflare.com", "pool.ntp.org");
      return true;
    }
    if (!connected && m.wifiConnected) {
      m.wifiConnected = false;
      m.connected[0] = 0;
      if (m.screen == Screen::wifi) m.notice = "Disconnected";
      retry = now + 3000;
      return true;
    }
    if (joining && now - attempted >= 16000) {
      WiFi.disconnect(false, false);
      joining = false;
      m.connecting[0] = 0;
      if (saveJoin && m.screen == Screen::wifi) {
        if (typed && *candidate.password && m.editing < m.networks &&
            !std::strcmp(candidate.name, m.network[m.editing].name)) {
          m.go(Screen::password);
          password.restore(m, candidate.password);
          m.notice = "Could not join. Check password.";
        } else {
          m.notice = "Could not join. Check network.";
          if (m.editing < m.networks) m.focus = m.editing + 1;
        }
      } else if (m.screen == Screen::wifi) m.pending = Action::scan;
      wipe(&candidate, sizeof candidate);
      retry = now + 10000;
      return true;
    }
    if (!connected && !joining && *book.entries[0].name && int32_t(now-retry) >= 0 &&
        !m.wifiPage()) {
      if (autoIndex >= 4 || !*book.entries[autoIndex].name) autoIndex = 0;
      beginJoin(m, book.entries[autoIndex++], now, false);
      return true;
    }
    return masked;
  }

 public:
  explicit Device(shell::State& s) : screen(s) {}
  void start(Model& m) override {
    transfer.packet.transmit = cellular_board::writeData;
    a7682e::attachPacket(transfer.packet);
    if (!load("net_cfg1", config) || config.data > 1 || config.resetApn > 1 || config.apn[63] || !validApn(config.apn)) config = {};
    m.dataOn = config.data;
    std::strcpy(m.apn, config.apn);
    if (!load("wifi_saved1", book)) book = {};
    for (auto& s : book.entries) if (s.name[32] || s.password[63]) s = {};
    account::load(m, account::preferred(), transfer.key);
    wipe(transfer.key, sizeof transfer.key);
  }
  bool pump(Model& m, Action action, uint32_t now, bool suspended) override {
    bool changed = usb(m, action, now);
    if (action == Action::toggleData || action == Action::saveApn) {
      Config next = config;
      if (action == Action::toggleData) next.data = !next.data;
      else if (validApn(m.entry)) {
        next.resetApn = !*m.entry && (*config.apn || config.resetApn);
        std::strcpy(next.apn, m.entry);
      }
      else { m.notice = "Invalid APN"; return true; }
      if (storage::write("net_cfg1", &next, sizeof next)) {
        config = next;
        m.dataOn = config.data;
        std::strcpy(m.apn, config.apn);
        if (action == Action::saveApn) m.go(Screen::data);
      } else {
        if (screen.shade.open) screen.preferences.error = settings::Error::save;
        m.notice = "Setting not saved";
      }
    }
    const bool connected = transfer.up.load();
    if (m.mobileUp != connected) {
      m.mobileUp = connected;
      changed = true;
    }
    return wireless(m, action, now, suspended) || changed;
  }
  uint32_t period() const override {
    const auto now = std::time(nullptr);
    struct tm utc{};
    return gmtime_r(&now, &utc) && utc.tm_year >= 125 ?
        (1900+utc.tm_year)*100 + utc.tm_mon+1 : 0;
  }
  void carrier(unsigned year, unsigned month, unsigned day, unsigned seconds) override {
    if (year < 2025 || year > 2037) return;
    struct tm utc{};
    utc.tm_year = year - 1900;
    utc.tm_mon = month-1;
    utc.tm_mday = day;
    utc.tm_hour = seconds/3600;
    utc.tm_min = seconds/60%60;
    utc.tm_sec = seconds%60;
    // Arduino's default clock and configTime above both use UTC.
    timeval now{std::mktime(&utc),0};
    if (now.tv_sec > 0) settimeofday(&now, nullptr);
  }
  bool saveUsage(Provider p, const Usage& value) override { return account::saveUsage(p, value); }
  bool selectProvider(Model& m, Provider p) override {
    if (running || armed) return false;
    const bool ok = account::select(m, p, transfer.key);
    wipe(transfer.key, sizeof transfer.key);
    return ok;
  }
  const char* submit(Provider provider, Route route, const Thread& history, const char* prompt) override {
    if (running) return "Wait for previous request";
    if (!period()) return "Waiting for network time";
    if (!requestBody(transfer.body, provider, history, prompt)) return "Request too large";
    if (!account::readKey(provider, transfer.key)) {
      wipe(transfer.key, sizeof transfer.key);
      wipe(transfer.body, sizeof transfer.body);
      return "Check API key";
    }
    transfer.provider = provider;
    transfer.route = route;
    transfer.resetApn = config.resetApn;
    std::strcpy(transfer.apn, config.apn);
    transfer.cancel.store(false);
    transfer.done.store(false);
    transfer.reply.~Reply();
    new (&transfer.reply) Reply();
    running = xTaskCreatePinnedToCore([](void* arg) {
      static_cast<Transfer*>(arg)->run();
      vTaskDelete(nullptr);
    }, "atlas-chat", 16384, &transfer, 1, nullptr, 0) == pdPASS;
    if (!running) {
      wipe(transfer.key, sizeof transfer.key);
      wipe(transfer.body, sizeof transfer.body);
      return "Not enough memory";
    }
    return nullptr;
  }
  void cancel() override { transfer.cancel.store(true); }
  const Reply* result() override { return running && transfer.done.load() ? &transfer.reply : nullptr; }
  void release() override {
    if (transfer.route == Route::mobile && config.resetApn && !transfer.resetApn) {
      config.resetApn = 0;
      storage::write("net_cfg1", &config, sizeof config);
    }
    running = false;
  }
  bool idle() const override { return !running; }
};
}
void bind(shell::State& s, records::Files& files) {
  // Set before USBCDC::begin. A full import frame can be 268 bytes.
  Serial.setRxBufferSize(512);
  void* d = heap_caps_malloc(sizeof(Device), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  void* h = heap_caps_malloc(sizeof(Service), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!d || !h) { heap_caps_free(d); heap_caps_free(h); return; }
  auto* device = new(d) Device(s);
  service() = new(h) Service(files, *device);
}
}
#endif
