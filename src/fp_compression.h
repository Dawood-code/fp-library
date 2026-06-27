#ifndef FP_COMPRESSION_H
#define FP_COMPRESSION_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_compression_init(void);
void fp_compression_shutdown(void);

uint32_t fp_compression_bound(uint32_t input_len, fp_compression_algo_t algo);
fp_error_t fp_compression_compress(const uint8_t* input, uint32_t input_len,
                                    uint8_t* output, uint32_t* output_len,
                                    fp_compression_algo_t algo);
fp_error_t fp_compression_decompress_internal(const uint8_t* input, uint32_t input_len,
                                               uint8_t* output, uint32_t* output_len,
                                               fp_compression_algo_t algo);

typedef uint32_t (*fp_compression_hash_fn)(const uint8_t* data, uint32_t len);
uint32_t fp_compression_hash_lz4(const uint8_t* data, uint32_t len);
uint32_t fp_compression_hash_stub(const uint8_t* data, uint32_t len);

fp_error_t fp_compression_rle_compress(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len);
fp_error_t fp_compression_rle_decompress(const uint8_t* input, uint32_t input_len,
                                          uint8_t* output, uint32_t* output_len);
fp_error_t fp_compression_delta_encode(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len);
fp_error_t fp_compression_delta_decode(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len);
fp_error_t fp_compression_xor_compress(const uint8_t* input, uint32_t input_len,
                                        uint8_t* output, uint32_t* output_len,
                                        uint8_t key_byte);

#ifdef __cplusplus
}
#endif

#endif
