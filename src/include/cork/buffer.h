#ifndef CORK_BUFFER_H
#define CORK_BUFFER_H

#include "cork/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t *data;
    uint32_t offset;
    uint32_t capacity;
    uint32_t shadow_offsets[CORK_SHADOW_SLOTS];
    uint32_t shadow_count;
    uint32_t transaction_depth;
} cork_buffer;

void cork_buffer_init(cork_buffer *buf);
void cork_buffer_destroy(cork_buffer *buf);
cork_status cork_buffer_ensure_capacity(cork_buffer *buf, uint32_t additional);
cork_status cork_buffer_write_byte(cork_buffer *buf, uint8_t value);
cork_status cork_buffer_write_bytes(cork_buffer *buf, const void *data, uint32_t length);
cork_status cork_buffer_write_uint32(cork_buffer *buf, uint32_t value);
cork_status cork_buffer_write_varint(cork_buffer *buf, uint64_t value);
cork_status cork_buffer_skip(cork_buffer *buf, uint32_t count);
uint32_t cork_buffer_remaining(const cork_buffer *buf);
cork_status cork_buffer_reserve(cork_buffer *buf, uint32_t capacity);
void cork_buffer_clear(cork_buffer *buf);
void cork_buffer_push_shadow(cork_buffer *buf);
cork_status cork_buffer_pop_shadow(cork_buffer *buf);

#ifdef __cplusplus
}
#endif

#endif
