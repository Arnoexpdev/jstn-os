#pragma once
// Included only by the T-Deck internet binding. One worker, one request.
#include "../online/http.h"
#include "../cellular/packet.h"
#include "chat_response.h"
#include <WiFi.h>
// Arduino ships a different esp_crt_bundle.h for a user-supplied bundle.
// Bind the SDK function from libmbedtls with its built-in root store.
#include <esp_err.h>
extern "C" esp_err_t esp_crt_bundle_attach(void* config);
#include <mbedtls/ssl.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/platform_util.h>
#include <ctime>

namespace internet_board {
using namespace online;
class Transfer {
  using Op = cellular::Packet::Op;
  using Phase = cellular::Packet::Phase;
  WiFiClient wifi;
  uint32_t started = 0;
  bool connected = false, network = false;
  bool stopped() const { return cancel.load() || millis() - started > 95000; }

  // No UART reads on this task. Wait for the cooperative controller to
  // complete the exchange even on cancellation, so its buffers stay owned.
  int command(Op op, const char* cmd, unsigned n = 0) {
    const bool cleanup = op == Op::close || op == Op::shutdown;
    if ((!cleanup && stopped()) || !packet.queue(op, cmd, n)) return -1;
    const uint32_t queued = millis();
    while (packet.phase() != Phase::done) {
      if (((!cleanup && stopped()) || millis()-queued > (cleanup ? 3000u : 12000u)) &&
          packet.withdraw()) return -1;
      vTaskDelay(pdMS_TO_TICKS(5));
    }
    int rc = packet.result;
    packet.release();
    return rc;
  }
  bool connect() {
    if (route == Route::wifi) {
      if (!wifi.connect(host(provider), 443, 9000)) return false;
      wifi.setTimeout(3);
      return true;
    }
    char cmd[128];
    // A call can interrupt socket cleanup. Reconcile before a new request.
    int state = command(Op::status, "AT+NETOPEN?");
    if (state < 0 || (state && command(Op::shutdown, "AT+NETCLOSE"))) return false;
    if (command(Op::setup, "AT+CIPMODE=0") ||
        command(Op::setup, "AT+CIPTIMEOUT=25000,25000,12000")) return false;
    if (apn[0] || resetApn) {
      if (!validApn(apn)) return false;
      std::snprintf(cmd, sizeof cmd, "AT+CGDCONT=1,\"IP\",\"%s\"", apn);
      if (command(Op::setup, cmd)) return false;
      resetApn = false;
    }
    if (command(Op::network, "AT+NETOPEN")) return false;
    network = true;
    up.store(true);
    if (command(Op::setup, "AT+CIPRXGET=1")) return false;
    std::snprintf(cmd, sizeof cmd, "AT+CIPOPEN=0,\"TCP\",\"%s\",443", host(provider));
    connected = command(Op::connect, cmd) == 0;
    return connected;
  }
  void disconnect() {
    wifi.stop();
    if (connected) command(Op::close, "AT+CIPCLOSE=0");
    if (network) command(Op::shutdown, "AT+NETCLOSE");
    network = connected = false;
    up.store(false);
  }
  int write(const uint8_t* data, size_t n) {
    if (stopped()) return -1;
    if (route == Route::wifi) {
      const auto sent = wifi.write(data, n);
      return sent ? int(sent) : -1;
    }
    if (packet.disconnected.load()) return -1;
    if (n > packet.chunk) n = packet.chunk;
    char cmd[40];
    std::snprintf(cmd, sizeof cmd, "AT+CIPSEND=0,%u", unsigned(n));
    std::memcpy(packet.bytes, data, n);
    return command(Op::send, cmd, n);
  }
  int read(uint8_t* data, size_t n) {
    if (route == Route::wifi) {
      while (!stopped()) {
        if (wifi.available()) return wifi.read(data, n);
        if (!wifi.connected()) break;
        vTaskDelay(pdMS_TO_TICKS(10));
      }
      return -1;
    }
    int available = 0;
    while (!stopped()) {
      available = command(Op::available, "AT+CIPRXGET=4,0");
      if (available < 0) return -1;
      if (available) break;
      if (packet.disconnected.load()) return -1;
      vTaskDelay(pdMS_TO_TICKS(90));
    }
    if (available <= 0) return -1;
    if (n > size_t(available)) n = available;
    if (n > packet.chunk) n = packet.chunk;
    char cmd[40];
    std::snprintf(cmd, sizeof cmd, "AT+CIPRXGET=3,0,%u", unsigned(n));
    const int got = command(Op::receive, cmd, n);
    if (got > 0) std::memcpy(data, packet.bytes, got);
    return got > 0 ? got : -1;
  }

  mbedtls_ssl_context ssl;
  mbedtls_ssl_config conf;
  mbedtls_entropy_context entropy;
  mbedtls_ctr_drbg_context random;
  const char* secure() {
    if (mbedtls_ctr_drbg_seed(&random, mbedtls_entropy_func, &entropy, nullptr, 0))
      return "TLS random source failed";
    if (mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                    MBEDTLS_SSL_PRESET_DEFAULT)) return "TLS setup failed";
    if (esp_crt_bundle_attach(&conf) != ESP_OK) return "Cannot load trusted certificates";
    mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &random);
    constexpr auto lowMemory = "Low TLS memory. Restart phone.";
    const int setup = mbedtls_ssl_setup(&ssl, &conf);
    if (setup == MBEDTLS_ERR_SSL_ALLOC_FAILED) return lowMemory;
    if (setup || mbedtls_ssl_set_hostname(&ssl, host(provider))) return "TLS setup failed";
    mbedtls_ssl_set_bio(&ssl, this,
        [](void* ctx, const uint8_t* bytes, size_t n) {
          const int sent = static_cast<Transfer*>(ctx)->write(bytes, n);
          return sent > 0 ? sent : MBEDTLS_ERR_NET_SEND_FAILED;
        },
        [](void* ctx, uint8_t* bytes, size_t n) {
          const int got = static_cast<Transfer*>(ctx)->read(bytes, n);
          return got > 0 ? got : MBEDTLS_ERR_NET_RECV_FAILED;
        }, nullptr);
    int result = mbedtls_ssl_handshake(&ssl);
    // A modem socket can disappear during setup. Recover only a transport
    // failure, once, before any HTTP bytes and within the original deadline.
    if (route == Route::mobile && !stopped() &&
        (result == MBEDTLS_ERR_NET_RECV_FAILED || result == MBEDTLS_ERR_NET_SEND_FAILED)) {
      disconnect();
      if (mbedtls_ssl_session_reset(&ssl) || mbedtls_ssl_set_hostname(&ssl, host(provider)))
        return "TLS reset failed";
      if (stopped() || !connect()) return "SIM link lost. Check signal.";
      result = mbedtls_ssl_handshake(&ssl);
    }
    if (result == MBEDTLS_ERR_SSL_ALLOC_FAILED || result == MBEDTLS_ERR_X509_ALLOC_FAILED) return lowMemory;
    if (result == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) return "Certificate not trusted";
    if (result) return route == Route::wifi ? "Wi-Fi TLS failed. Check network." : "SIM TLS failed. Try Wi-Fi.";
    const auto* peer = mbedtls_ssl_get_peer_cert(&ssl);
    if (mbedtls_ssl_get_verify_result(&ssl) || !peer) return "Certificate not verified";
    time_t t = std::time(nullptr);
    std::tm now{};
    if (!gmtime_r(&t, &now) || !validDates(peer, now)) return "Check network time or cert dates";
    return nullptr;
  }
  bool sendText(const char* text) {
    size_t n = std::strlen(text);
    while (n && !stopped()) {
      int sent = mbedtls_ssl_write(&ssl, reinterpret_cast<const uint8_t*>(text), n);
      if (sent <= 0) return false;
      text += sent;
      n -= sent;
    }
    return !n;
  }
  const char* perform() {
    if (!connect()) return route == Route::wifi ? "Wi-Fi connection failed" : "Check SIM data and APN";
    if (const auto* error = secure()) return error;
    char header[600];
    const bool sent = requestHeader(header, provider, key, std::strlen(body)) &&
                      sendText(header) && sendText(body);
    mbedtls_platform_zeroize(header, sizeof header);
    if (!sent) return "Send interrupted. Check usage.";
    const int status = receive([&](char* dest, size_t length) {
      if (stopped()) return -1;
      return mbedtls_ssl_read(&ssl, reinterpret_cast<uint8_t*>(dest), length);
    }, body, reply.limits);
    if (!status) return "Reply lost. Check usage.";
    parse(body, status, reply, provider);
    return reply.error;
  }
 public:
  Route route = Route::offline;
  Provider provider = Provider::openai;
  cellular::Packet packet;
  bool resetApn = false;
  char apn[64]{}, body[bodyCapacity]{}, key[257]{};
  std::atomic<bool> cancel{false}, done{false}, up{false};
  Reply reply;
  void run() {
    started = millis();
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&random);
    mbedtls_ssl_config_init(&conf);
    mbedtls_ssl_init(&ssl);
    reply.error = perform();
    mbedtls_platform_zeroize(key, sizeof key);
    mbedtls_platform_zeroize(body, sizeof body);
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&conf);
    mbedtls_ctr_drbg_free(&random);
    mbedtls_entropy_free(&entropy);
    disconnect();
    done.store(true);
  }
};
}
