#ifndef FP_SECURITY_H
#define FP_SECURITY_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_security_init(void);
void fp_security_shutdown(void);

fp_crypto_context_t* fp_security_get_current(void);
fp_crypto_context_t* fp_security_get_pending(void);

fp_error_t fp_security_apply_context(fp_crypto_context_t* ctx);
void fp_security_rollback(void);

fp_error_t fp_security_derive_key(const uint8_t* master_key, uint32_t master_len,
                                   uint8_t* derived_key, uint32_t derived_len,
                                   uint32_t iteration);

uint32_t fp_security_generate_nonce(void);
bool fp_security_verify_integrity(const uint8_t* data, uint32_t length,
                                   const uint8_t* expected_hash);

fp_error_t fp_security_set_key(const uint8_t* key, uint32_t key_len);
uint32_t fp_security_get_key_length(void);
bool fp_security_is_initialized(void);
void fp_security_clear_contexts(void);

#ifdef __cplusplus
}
#endif

#endif
