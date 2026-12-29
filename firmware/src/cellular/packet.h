#pragma once
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cstdint>

namespace cellular {
// One hand-off at a time. The TLS task owns the buffers only in idle/done.
// The controller is the sole serial reader and owns all AT scheduling.
class Packet {
 public:
  enum class Op { setup, status, network, connect, send, receive, available, close, shutdown };
  enum class Phase { idle, queued, running, done };
  using BinaryWrite = size_t (*)(const uint8_t*, size_t);
  static constexpr unsigned chunk = 144; // hex fits the existing SMS line buffer
  char command[128]{};
  uint8_t bytes[chunk]{};
  int result = -1;
  std::atomic<bool> disconnected{false};
  BinaryWrite transmit = nullptr;

  Phase phase() const { return state.load(); }
  bool queue(Op op, const char* cmd, unsigned n = 0) {
    if (phase() != Phase::idle || n > chunk || std::strlen(cmd) >= sizeof(command)) return false;
    std::strcpy(command, cmd);
    operation = op;
    requested = n;
    result = -1;
    ack = event = payload = prompted = false;
    if (op == Op::connect) disconnected.store(false);
    state.store(Phase::queued);
    return true;
  }
  void release() { if (phase() == Phase::done) state.store(Phase::idle); }
  bool withdraw() {
    Phase expected = Phase::queued;
    return state.compare_exchange_strong(expected, Phase::idle);
  }
  bool take(uint32_t now) {
    Phase expected = Phase::queued;
    if (!state.compare_exchange_strong(expected, Phase::running)) return false;
    deadline = now + (operation == Op::setup || operation == Op::receive ||
                      operation == Op::available ? 10000 : 32000);
    return true;
  }
  bool expired(uint32_t now) const {
    return phase() == Phase::running && int32_t(now - deadline) >= 0;
  }
  void fail() {
    disconnected.store(true);
    if (phase() == Phase::running) finish(-1);
  }
  bool prompt() {
    if (phase() != Phase::running || operation != Op::send || prompted) return false;
    prompted = true;
    if (!transmit || transmit(bytes, requested) != requested) fail();
    return true;
  }
  // Event lines can follow OK while a different owner is using the UART.
  bool line(const char* value, bool ours) {
    if (!std::strncmp(value, "+IPCLOSE:", 9) || !std::strncmp(value, "+CIPEVENT:", 10)) {
      disconnected.store(true);
      return true;
    }
    if (phase() != Phase::running) return false;
    int a = -1, b = -1;
    if (ours && !std::strcmp(value, "OK")) {
      ack = true;
      if (operation == Op::setup) { finish(0); return true; }
      if (operation == Op::receive || operation == Op::available || operation == Op::status) {
        finish(event && !payload ? result : -1);
        return true;
      }
    } else if (ours && (!std::strcmp(value, "ERROR") || !std::strncmp(value, "+CME ERROR:", 11) ||
                          !std::strncmp(value, "+CMS ERROR:", 11))) {
      finish(-1);
      return true;
    } else if (ours && operation == Op::status && std::sscanf(value, "+NETOPEN: %d", &a) == 1) {
      event = true;
      result = a == 0 || a == 1 ? a : -1;
    } else if (operation == Op::network && std::sscanf(value, "+NETOPEN: %d", &a) == 1) {
      event = true;
      result = a == 0 ? 0 : -1;
    } else if (operation == Op::connect && std::sscanf(value, "+CIPOPEN: 0,%d", &a) == 1) {
      event = true;
      result = a == 0 ? 0 : -1;
    } else if (operation == Op::send && std::sscanf(value, "+CIPSEND: 0,%d,%d", &a, &b) == 2) {
      event = true;
      result = prompted && a == int(requested) && b == a ? b : -1;
    } else if (operation == Op::close && std::sscanf(value, "+CIPCLOSE: 0,%d", &a) == 1) {
      event = true;
      result = a == 0 ? 0 : -1;
    } else if (operation == Op::shutdown && std::sscanf(value, "+NETCLOSE: %d", &a) == 1) {
      event = true;
      result = a == 0 ? 0 : -1;
    } else if (ours && operation == Op::available && std::sscanf(value, "+CIPRXGET: 4,0,%d", &a) == 1) {
      event = true;
      result = a;
    } else if (ours && operation == Op::receive &&
               std::sscanf(value, "+CIPRXGET: 3,0,%d,%d", &a, &b) == 2) {
      event = true;
      result = a >= 0 && a <= int(requested) ? a : -1;
      payload = result > 0;
    } else if (ours && payload && std::strlen(value) == 2u * unsigned(result)) {
      for (int i = 0; i < result; ++i) {
        int hi = hex(value[2*i]), lo = hex(value[2*i+1]);
        if (hi < 0 || lo < 0) { result = -1; break; }
        bytes[i] = uint8_t(hi * 16 + lo);
      }
      payload = false;
    } else return false;
    if (ack && event) finish(result);
    return true;
  }
 private:
  std::atomic<Phase> state{Phase::idle};
  uint32_t deadline = 0;
  Op operation = Op::setup;
  unsigned requested = 0;
  bool ack = false, event = false, payload = false, prompted = false;
  void finish(int status) { result = status; state.store(Phase::done); }
  static int hex(char c) {
    if (c >= '0' && c <= '9') return c-'0';
    if (c >= 'A' && c <= 'F') return c-'A'+10;
    if (c >= 'a' && c <= 'f') return c-'a'+10;
    return -1;
  }
};
}
