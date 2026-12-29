#pragma once
struct mbedtls_ctr_drbg_context {};
inline void mbedtls_ctr_drbg_init(mbedtls_ctr_drbg_context*) {}
inline void mbedtls_ctr_drbg_free(mbedtls_ctr_drbg_context*) {}
inline int mbedtls_ctr_drbg_seed(...) { return 0; }
inline int mbedtls_ctr_drbg_random(...) { return 0; }
