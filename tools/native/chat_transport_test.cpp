// Run the actual worker with a scripted modem, fake TLS and synthetic credentials.
// No sockets, physical UART, RTC changes or API access.
#include "platform/chat_transport.h"
#include <algorithm>
#include <cassert>
#include <string>

using namespace online;
using std::string;
namespace {
enum class Case {
  normal, dropRead, dropWrite, dropTwice, cancel, deadline, resetFailure,
  badCertificate, badFlags, noPeer, expired, noMemory, badAfterDrop, lostReply
};
Case scenario;
cellular::Packet* socket;
uint32_t now;
int connects, handshakes, resets;
string expected, wire, response;
bool verified;
}

uint32_t millis() { return now; }
bool WiFiClient::connect(const char* name, int port, int) {
  assert(name == expected && port == 443);
  ++connects;
  return true;
}
void vTaskDelay(int ms) {
  now += ms;
  auto& p = *socket;
  assert(p.take(now));
  const string cmd = p.command;
  if (cmd == "AT+NETOPEN?" || cmd == "AT+NETOPEN") p.line("+NETOPEN: 0", true);
  else if (cmd == "AT+CIPOPEN=0,\"TCP\",\"" + expected + "\",443") {
    ++connects;
    p.line("+CIPOPEN: 0,0", true);
  } else if (cmd == "AT+CIPCLOSE=0") p.line("+CIPCLOSE: 0,0", true);
  else if (cmd == "AT+NETCLOSE") p.line("+NETCLOSE: 0", true);
  else if (cmd == "AT+CIPRXGET=4,0") {
    assert(p.line("ERROR", true));
    return;
  } else assert(cmd == "AT+CIPMODE=0" || cmd == "AT+CIPTIMEOUT=25000,25000,12000" ||
                cmd == "AT+CIPRXGET=1");
  assert(p.line("OK", true));
}

extern "C" esp_err_t esp_crt_bundle_attach(void*) { return ESP_OK; }
int mbedtls_ssl_session_reset(mbedtls_ssl_context* ssl) {
  ++resets;
  ssl->host = nullptr;
  return scenario == Case::resetFailure ? -1 : 0;
}
int mbedtls_ssl_handshake(mbedtls_ssl_context* ssl) {
  assert(ssl->host && ssl->host == expected);
  ++handshakes;
  if (scenario == Case::cancel) static_cast<internet_board::Transfer*>(ssl->io)->cancel.store(true);
  if (scenario == Case::deadline) now += 95001;
  if (scenario == Case::dropTwice ||
      (handshakes == 1 && (scenario == Case::dropRead || scenario == Case::badAfterDrop ||
                           scenario == Case::resetFailure))) {
    uint8_t byte;
    return ssl->receive(ssl->io, &byte, 1);
  }
  if ((scenario == Case::dropWrite && handshakes == 1) ||
      scenario == Case::cancel || scenario == Case::deadline) return MBEDTLS_ERR_NET_SEND_FAILED;
  if (scenario == Case::badCertificate || scenario == Case::badAfterDrop)
    return MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
  return scenario == Case::noMemory ? MBEDTLS_ERR_SSL_ALLOC_FAILED : 0;
}
int mbedtls_ssl_get_verify_result(const mbedtls_ssl_context*) {
  verified = scenario != Case::badFlags;
  return verified ? 0 : 1;
}
const Certificate* mbedtls_ssl_get_peer_cert(const mbedtls_ssl_context*) {
  static const Certificate good{{2025,1,1,0,0,0}, {2099,1,1,0,0,0}, nullptr};
  static const Certificate old{{2010,1,1,0,0,0}, {2011,1,1,0,0,0}, nullptr};
  return scenario == Case::noPeer ? nullptr : scenario == Case::expired ? &old : &good;
}
int mbedtls_ssl_write(mbedtls_ssl_context*, const uint8_t* data, size_t n) {
  assert(verified);
  wire.append(reinterpret_cast<const char*>(data), n);
  return int(n);
}
int mbedtls_ssl_read(mbedtls_ssl_context*, uint8_t* data, size_t n) {
  if (scenario == Case::lostReply) return MBEDTLS_ERR_NET_RECV_FAILED;
  const auto count = std::min(n, response.size());
  std::memcpy(data, response.data(), count);
  response.erase(0, count);
  return int(count);
}

void run(Provider provider, Route route, Case test) {
  scenario = test;
  connects = handshakes = resets = 0;
  wire.clear();
  now = 0;
  verified = false;
  const bool google = provider == Provider::gemini;
  expected = google ? "generativelanguage.googleapis.com" : "api.openai.com";
  const string answer = google ?
      R"({"candidates":[{"finishReason":"STOP","content":{"role":"model","parts":[{"text":"OK"}]}}]})" :
      R"({"status":"completed","output":[{"type":"message","role":"assistant","content":[{"type":"output_text","text":"OK"}]}]})";
  response = "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(answer.size()) + "\r\n\r\n" + answer;
  internet_board::Transfer t;
  socket = &t.packet;
  t.provider = provider;
  t.route = route;
  const string key = (google ? "AQ." : "sk-") + string(32, 'x');
  std::strcpy(t.key, key.c_str());
  assert(requestBody(t.body, provider, Thread{}, "synthetic"));
  const string body = t.body;
  t.run();
  assert(t.done && !t.up && !*t.key && !*t.body);
  const bool reconnect = route == Route::mobile &&
      (test == Case::dropRead || test == Case::dropWrite || test == Case::dropTwice ||
       test == Case::badAfterDrop);
  assert(connects == (reconnect ? 2 : 1) && handshakes == connects);
  assert(resets == int(reconnect || (route == Route::mobile && test == Case::resetFailure)));
  if (test == Case::normal || test == Case::lostReply ||
      (reconnect && (test == Case::dropRead || test == Case::dropWrite))) {
    char header[600];
    assert(requestHeader(header, provider, key.c_str(), body.size()));
    assert(wire == header + body);
    if (test == Case::lostReply) assert(t.reply.error && std::strstr(t.reply.error, "Reply lost"));
    else assert(!t.reply.error && string(t.reply.answer) == "OK");
  } else {
    assert(wire.empty() && t.reply.error);
    assert((std::strstr(t.reply.error, "time") != nullptr) == (test == Case::expired));
  }
}

int main() {
  for (auto provider : {Provider::gemini, Provider::openai})
    for (auto route : {Route::wifi, Route::mobile})
      for (auto test : {Case::normal, Case::dropRead, Case::dropWrite, Case::dropTwice,
                        Case::cancel, Case::deadline, Case::resetFailure, Case::badCertificate,
                        Case::badFlags, Case::noPeer, Case::expired, Case::noMemory,
                        Case::badAfterDrop, Case::lostReply})
        run(provider, route, test);
}
