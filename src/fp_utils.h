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

#ifdef __cplusplus
}
#endif

#endif
