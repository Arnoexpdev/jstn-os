#pragma once
#include "history.h"

namespace online {
struct Reply {
  char answer[maxAnswer + 1]{};
  const char* error = nullptr;
  bool accounted = false, limited = false;
  Limits limits;
  Totals tokens;
};
inline void add(Totals& t, const Totals& v) {
  ++t.requests;
  t.input += v.input;
  t.output += v.output;
  t.cached += v.cached;
  t.writes += v.writes;
}
inline void account(Usage& usage, uint32_t period, const Totals& v) {
  add(usage.all, v);
  if (!period) return;
  if (period != usage.period) {
    usage.month = {};
    usage.period = period;
  }
  add(usage.month, v);
}
// Board owns blocking network work and credential buffers. All calls here
// are made by the cooperative runtime. Results stay valid until release.
struct Port {
  virtual void carrier(unsigned, unsigned, unsigned, unsigned) {}
  virtual void start(Model&) = 0;
  virtual bool pump(Model&, Action, uint32_t now, bool suspended) = 0;
  virtual bool selectProvider(Model&, Provider) = 0;
  virtual const char* submit(Provider, Route, const Thread&, const char* prompt) = 0;
  virtual void cancel() = 0;
  virtual const Reply* result() = 0;
  virtual void release() = 0;
  virtual bool idle() const = 0;
  virtual bool saveUsage(Provider, const Usage&) = 0;
  virtual uint32_t period() const = 0;
  virtual ~Port() = default;
};

class Service {
  History history;
  Port& device;
  bool cancelled = false;
  Route active = Route::offline;
 public:
  Service(records::Files& files, Port& port) : history(files), device(port) {}
  void start(Model& m) {
    m.enabled = true;
    device.start(m);
  }
  void carrier(unsigned y, unsigned m, unsigned d, unsigned sec) { device.carrier(y,m,d,sec); }
  bool idle() const { return device.idle(); }
  bool poll(Model& m, uint32_t now, bool suspended, bool call) {
    const auto action = m.pending;
    bool changed = m.waiting();
    const auto route = m.route();
    m.pending = Action::none;
    if ((suspended || call) && m.password.visible) {
      m.password.hide();
      changed = true;
    }
    changed = device.pump(m, action, now, suspended) || changed;
    if (action == Action::selectProvider && m.screen == Screen::providers && !m.busy &&
        !suspended && !call && m.focus < choices(m)) {
      if (!device.selectProvider(m, Provider(m.focus))) m.notice = "Provider not saved";
      else {
        back(m);
        m.limits = {};
        if (!history.list(m)) m.notice = "Chat storage unavailable";
        else if (m.fromChat && *m.draft) m.notice = "Draft kept. Review before sending.";
      }
    }
    if (route != m.route() && m.active()) changed = true;
    m.passwordKey = 0;
    const auto month = device.period();
    if (month && m.usage.period != month) {
      m.usage.month = {};
      m.usage.period = month;
      changed = true;
    }
    if (m.busy) {
      const bool lost = active == Route::wifi ? !m.wifiOn || !m.wifiConnected :
                          !m.dataOn || !m.cellular || !m.registered;
      if (!cancelled && (action == Action::cancel || suspended || lost || call)) {
        device.cancel();
        cancelled = true;
        m.notice = "Stopped. Request may be billed.";
        changed = true;
      }
      if (const Reply* r = device.result()) {
        if (r->accounted) {
          account(m.usage, month, r->tokens);
          if (!device.saveUsage(m.provider, m.usage)) m.usageError = true;
        }
        m.limits = r->limits;
        if (!cancelled) {
          if (r->error) m.notice = r->error;
          else if (!history.append(m, r->answer)) m.notice = "Save failed. Reopen Chat.";
          else m.notice = r->limited ? "Reply shortened" : nullptr;
        }
        m.busy = false;
        m.linkStatus = nullptr;
        device.release();
        changed = true;
      }
      return changed;
    }
    switch (action) {
      case Action::list:
        if (!history.list(m)) m.notice = "Chat storage unavailable";
        break;
      case Action::open:
        if (!history.open(m, m.editing)) m.notice = "Could not read chat";
        break;
      case Action::remove: {
        bool ok = history.remove(m, m.editing);
        m.go(Screen::recent);
        if (!ok) m.notice = "Could not remove chat";
        break;
      }
      case Action::previous: case Action::next:
        if (action == Action::previous && m.page) --m.page;
        if (action == Action::next && m.page + 1 < m.pages) ++m.page;
        history.show(m);
        break;
      case Action::send:
        if (suspended || call || m.route() == Route::offline) m.notice = "Offline. Draft kept.";
        else if (!m.configured) m.notice = "Set key in Settings > AI";
        else if (m.historyError || !history.belongsTo(m.provider)) m.notice = "Reopen Chat to retry storage";
        else {
          active = m.route();
          m.notice = device.submit(m.provider, active, history.thread(), m.draft);
          if (!m.notice) {
            m.busy = true;
            cancelled = false;
            m.linkStatus = linkName(active);
          }
        }
        break;
      default: break;
    }
    return changed;
  }
};
inline Service*& service() {
  static Service* instance = nullptr;
  return instance;
}
}
