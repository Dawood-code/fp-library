#ifndef FP_CRYPTO_H
#define FP_CRYPTO_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t fp_crc32_table[256];

fp_error_t fp_crypto_crc32_init(void);
uint32_t fp_crypto_crc32_compute(const uint8_t* data, uint32_t length);
uint32_t fp_crypto_crc32_update(uint32_t crc, const uint8_t* data, uint32_t length);

void fp_crypto_xor_block(uint8_t* data, uint32_t length, const uint8_t* key, uint32_t key_len);
void fp_crypto_apply_keystream(uint8_t* data, uint32_t length, uint32_t counter);

fp_error_t fp_crypto_init_context(fp_crypto_context_t* ctx, const uint8_t* key, uint32_t key_len,
                                   uint32_t flags);
void fp_crypto_free_context(fp_crypto_context_t* ctx);

#ifdef __cplusplus
}
#endif

#endif
