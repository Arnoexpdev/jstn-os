#pragma once
#include <cassert>
#include <cstddef>
#include <cstdint>

constexpr int MBEDTLS_ERR_SSL_ALLOC_FAILED = -0x7F00;
constexpr int MBEDTLS_ERR_X509_ALLOC_FAILED = -0x2880;
constexpr int MBEDTLS_ERR_X509_CERT_VERIFY_FAILED = -0x2700;
constexpr int MBEDTLS_SSL_VERIFY_REQUIRED = 2;
constexpr int MBEDTLS_SSL_IS_CLIENT = 0;
constexpr int MBEDTLS_SSL_TRANSPORT_STREAM = 0;
constexpr int MBEDTLS_SSL_PRESET_DEFAULT = 0;

struct Date { int year, mon, day, hour, min, sec; };
struct Certificate { Date valid_from, valid_to; const Certificate* next; };
struct mbedtls_ssl_config {};
struct mbedtls_ssl_context {
  using Receive = int (*)(void*, uint8_t*, size_t);
  void* io;
  Receive receive;
  const char* host;
};
inline void mbedtls_ssl_config_init(mbedtls_ssl_config*) {}
inline int mbedtls_ssl_config_defaults(...) { return 0; }
inline void mbedtls_ssl_conf_authmode(mbedtls_ssl_config*, int mode) {
  assert(mode == MBEDTLS_SSL_VERIFY_REQUIRED);
}
inline void mbedtls_ssl_conf_rng(...) {}
inline void mbedtls_ssl_init(mbedtls_ssl_context*) {}
inline int mbedtls_ssl_setup(mbedtls_ssl_context*, mbedtls_ssl_config*) { return 0; }
inline int mbedtls_ssl_set_hostname(mbedtls_ssl_context* ssl, const char* host) {
  ssl->host = host;
  return 0;
}
inline void mbedtls_ssl_set_bio(mbedtls_ssl_context* ssl, void* io,
    int (*)(void*, const uint8_t*, size_t), mbedtls_ssl_context::Receive receive, void*) {
  ssl->io = io;
  ssl->receive = receive;
}
int mbedtls_ssl_handshake(mbedtls_ssl_context*);
int mbedtls_ssl_session_reset(mbedtls_ssl_context*);
int mbedtls_ssl_get_verify_result(const mbedtls_ssl_context*);
const Certificate* mbedtls_ssl_get_peer_cert(const mbedtls_ssl_context*);
int mbedtls_ssl_write(mbedtls_ssl_context*, const uint8_t*, size_t);
int mbedtls_ssl_read(mbedtls_ssl_context*, uint8_t*, size_t);
inline void mbedtls_ssl_free(mbedtls_ssl_context*) {}
inline void mbedtls_ssl_config_free(mbedtls_ssl_config*) {}
