#ifndef FP_CRYPTO_H
#define FP_CRYPTO_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern uint32_t fp_crc32_table[256];

fp_error_t fp_crypto_crc32_init(void);
uint32_t fp_crypto_crc32_compute(const uint8_t* data, uint32_t length);
uint32_t fp_crypto_crc32_update(uint32_t crc, const uint8_t* data, uint32_t length);

void fp_crypto_xor_block(uint8_t* data, uint32_t length, const uint8_t* key, uint32_t key_len);
void fp_crypto_apply_keystream(uint8_t* data, uint32_t length, uint32_t counter);

fp_error_t fp_crypto_init_context(fp_crypto_context_t* ctx, const uint8_t* key, uint32_t key_len,
                                   uint32_t flags);
void fp_crypto_free_context(fp_crypto_context_t* ctx);

fp_error_t fp_crypto_derive_key_hkdf(const uint8_t* salt, uint32_t salt_len,
                                      const uint8_t* ikm, uint32_t ikm_len,
                                      const uint8_t* info, uint32_t info_len,
                                      uint8_t* output, uint32_t output_len);
void fp_crypto_xor_with_key_stream(uint8_t* data, uint32_t length,
                                    const uint8_t* key, uint32_t key_len,
                                    uint32_t counter);
uint32_t fp_crypto_prng_next(void);
void fp_crypto_prng_bytes(uint8_t* output, uint32_t length);
uint32_t fp_crypto_rotl32(uint32_t value, int shift);
uint32_t fp_crypto_rotr32(uint32_t value, int shift);
uint32_t fp_crypto_bswap32(uint32_t value);
uint64_t fp_crypto_bswap64(uint64_t value);
uint32_t fp_crypto_compress_16bytes(const uint8_t* input, uint8_t* output);

#ifdef __cplusplus
}
#endif

#endif
