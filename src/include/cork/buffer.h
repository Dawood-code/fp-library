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

void cork_buffer_advance(cork_buffer *buf, uint32_t count);
cork_status cork_buffer_fill(cork_buffer *buf, uint8_t value, uint32_t count);
cork_status cork_buffer_insert(cork_buffer *buf, uint32_t pos, const void *data, uint32_t length);
cork_status cork_buffer_delete(cork_buffer *buf, uint32_t pos, uint32_t length);
cork_status cork_buffer_replace(cork_buffer *buf, uint32_t pos, uint32_t old_len, const void *data, uint32_t new_len);
cork_status cork_buffer_write_uint16(cork_buffer *buf, uint16_t value);
cork_status cork_buffer_write_uint64(cork_buffer *buf, uint64_t value);
cork_status cork_buffer_write_float(cork_buffer *buf, float value);
cork_status cork_buffer_write_double(cork_buffer *buf, double value);
cork_status cork_buffer_write_string(cork_buffer *buf, const char *str);
uint32_t cork_buffer_read_uint32(const cork_buffer *buf, uint32_t pos);
void cork_buffer_swap(cork_buffer *a, cork_buffer *b);
cork_status cork_buffer_copy(cork_buffer *dst, const cork_buffer *src);
bool cork_buffer_equal(const cork_buffer *a, const cork_buffer *b);
cork_status cork_buffer_append_char(cork_buffer *buf, char c);
cork_status cork_buffer_append_int(cork_buffer *buf, int64_t val);
cork_status cork_buffer_append_uint(cork_buffer *buf, uint64_t val);
cork_status cork_buffer_append_float(cork_buffer *buf, double val);
cork_status cork_buffer_write_fmt(cork_buffer *buf, const char *fmt, ...);
cork_status cork_buffer_write_repeated(cork_buffer *buf, uint8_t byte, uint32_t count);
void cork_buffer_trim(cork_buffer *buf, uint32_t new_size);
cork_status cork_buffer_fill(cork_buffer *buf, uint8_t byte, uint32_t count);
cork_status cork_buffer_append_buffer(cork_buffer *buf, const cork_buffer *other);
cork_status cork_buffer_prepend(cork_buffer *buf, const void *data, uint32_t len);
cork_status cork_buffer_insert(cork_buffer *buf, uint32_t pos, const void *data, uint32_t len);
cork_status cork_buffer_erase(cork_buffer *buf, uint32_t pos, uint32_t len);
void cork_buffer_pop(cork_buffer *buf, uint32_t len);
uint8_t cork_buffer_last(const cork_buffer *buf);
uint8_t cork_buffer_first(const cork_buffer *buf);
void cork_buffer_reverse(cork_buffer *buf);
cork_status cork_buffer_write_varint_raw(cork_buffer *buf, uint64_t value);
bool cork_buffer_starts_with(const cork_buffer *buf, const void *prefix, uint32_t len);
bool cork_buffer_ends_with(const cork_buffer *buf, const void *suffix, uint32_t len);
cork_status cork_buffer_write_uint16_be(cork_buffer *buf, uint16_t val);
cork_status cork_buffer_write_uint32_be(cork_buffer *buf, uint32_t val);
cork_status cork_buffer_write_uint64_be(cork_buffer *buf, uint64_t val);
cork_status cork_buffer_write_int8(cork_buffer *buf, int8_t val);
cork_status cork_buffer_write_int16(cork_buffer *buf, int16_t val);
cork_status cork_buffer_write_int32(cork_buffer *buf, int32_t val);
cork_status cork_buffer_write_int64(cork_buffer *buf, int64_t val);
cork_status cork_buffer_printf(cork_buffer *buf, const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif



/* end of buffer.h */


