#ifndef FP_BUFFER_H
#define FP_BUFFER_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_buffer_init(fp_buffer_t* buf, uint32_t initial_capacity);
fp_error_t fp_buffer_resize(fp_buffer_t* buf, uint32_t new_capacity);
void fp_buffer_free(fp_buffer_t* buf);
fp_error_t fp_buffer_write(fp_buffer_t* buf, const uint8_t* data, uint32_t length);
fp_error_t fp_buffer_read(fp_buffer_t* buf, uint8_t* out, uint32_t length);
uint32_t fp_buffer_remaining(const fp_buffer_t* buf);
void fp_buffer_reset(fp_buffer_t* buf);

fp_error_t fp_buffer_ensure_capacity(fp_buffer_t* buf, uint32_t needed);

#ifdef __cplusplus
}
#endif

#endif
