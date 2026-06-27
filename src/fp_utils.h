#ifndef FP_UTILS_H
#define FP_UTILS_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t fp_utils_hash32(const uint8_t* data, uint32_t length, uint32_t seed);
uint32_t fp_utils_round_up_pow2(uint32_t value);
uint32_t fp_utils_clamp(uint32_t value, uint32_t min_val, uint32_t max_val);
uint32_t fp_utils_read_u16_le(const uint8_t* data);
uint32_t fp_utils_read_u32_le(const uint8_t* data);
void fp_utils_write_u16_le(uint8_t* dest, uint16_t value);
void fp_utils_write_u32_le(uint8_t* dest, uint32_t value);

int32_t fp_utils_safe_sub(uint32_t a, uint32_t b);
uint32_t fp_utils_safe_add(uint32_t a, uint32_t b);
bool fp_utils_validate_range(const uint8_t* base, uint32_t base_len,
                              const uint8_t* ptr, uint32_t access_len);

void fp_utils_memxor(uint8_t* dest, const uint8_t* src, uint32_t length);
void fp_utils_reverse_copy(uint8_t* dest, const uint8_t* src, uint32_t length);

fp_error_t fp_async_init(void);
void fp_async_shutdown(void);
fp_error_t fp_async_enqueue(fp_async_callback_t callback, void* context, uint32_t delay_ms);
void fp_async_process_queue(void);
uint32_t fp_async_pending_count(void);

fp_error_t fp_utils_hex_encode(const uint8_t* input, uint32_t input_len,
                                char* output, uint32_t* output_len);
fp_error_t fp_utils_hex_decode(const char* input, uint32_t input_len,
                                uint8_t* output, uint32_t* output_len);

uint32_t fp_utils_base64_encode_size(uint32_t input_len);
fp_error_t fp_utils_base64_encode(const uint8_t* input, uint32_t input_len,
                                   char* output, uint32_t* output_len);
fp_error_t fp_utils_base64_decode(const char* input, uint32_t input_len,
                                   uint8_t* output, uint32_t* output_len);

uint32_t fp_utils_popcount32(uint32_t value);
uint32_t fp_utils_bit_scan_forward(uint32_t value);
uint32_t fp_utils_bit_scan_reverse(uint32_t value);
bool fp_utils_is_power_of_two(uint32_t value);
uint32_t fp_utils_next_power_of_two(uint32_t value);

int32_t fp_utils_strincmp(const char* a, const char* b, uint32_t n);
void fp_utils_strtolower(char* str, uint32_t len);
void fp_utils_strtoupper(char* str, uint32_t len);
uint32_t fp_utils_strnlen_safe(const char* str, uint32_t max_len);

uint32_t fp_utils_hash_fnv1a(const uint8_t* data, uint32_t length);
uint32_t fp_utils_hash_djb2(const uint8_t* data, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif
