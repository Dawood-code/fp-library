#ifndef CORK_READER_H
#define CORK_READER_H

#include "cork/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const uint8_t *data;
    uint32_t size;
    uint32_t offset;
} cork_reader;

void cork_reader_init(cork_reader *rd, const void *data, uint32_t size);
cork_status cork_reader_read_byte(cork_reader *rd, uint8_t *value);
cork_status cork_reader_read_bytes(cork_reader *rd, uint32_t len, const void **out);
cork_status cork_reader_read_bytes_fast(cork_reader *rd, uint32_t len, const void **out);
cork_status cork_reader_read_varint(cork_reader *rd, uint64_t *value);
cork_status cork_reader_read_fixed32(cork_reader *rd, uint32_t *value);
cork_status cork_reader_skip(cork_reader *rd, uint32_t count);
cork_status cork_reader_skip_field(cork_reader *rd, uint32_t wire_type);
uint32_t cork_reader_remaining(const cork_reader *rd);
cork_reader cork_reader_slice(cork_reader *rd, uint32_t length);

cork_status cork_reader_skip_to(cork_reader *rd, uint32_t target_offset);
cork_status cork_reader_find(cork_reader *rd, const uint8_t *pattern, uint32_t pattern_len, uint32_t *pos);
cork_status cork_reader_peek(cork_reader *rd, uint8_t *value, uint32_t ahead);
cork_status cork_reader_read_string(cork_reader *rd, char *buf, uint32_t buf_size);
cork_status cork_reader_read_line(cork_reader *rd, char *buf, uint32_t buf_size);
cork_status cork_reader_read_until(cork_reader *rd, uint8_t delimiter, const void **out, uint32_t *len);
cork_status cork_reader_read_varint32(cork_reader *rd, uint32_t *value);
cork_status cork_reader_read_varint64(cork_reader *rd, uint64_t *value);
cork_status cork_reader_read_svarint(cork_reader *rd, int64_t *value);
bool cork_reader_is_eof(const cork_reader *rd);
uint32_t cork_reader_tell(const cork_reader *rd);
cork_status cork_reader_seek(cork_reader *rd, uint32_t offset);
cork_status cork_reader_align(cork_reader *rd, uint32_t alignment);
void cork_reader_rewind(cork_reader *rd);
cork_status cork_reader_read_tag(cork_reader *rd, uint32_t *field_number, uint32_t *wire_type);
cork_status cork_reader_skip_field(cork_reader *rd, uint32_t wire_type);
cork_status cork_reader_read_int32(cork_reader *rd, int32_t *value);
cork_status cork_reader_read_uint32(cork_reader *rd, uint32_t *value);
cork_status cork_reader_read_int64(cork_reader *rd, int64_t *value);
cork_status cork_reader_read_bool(cork_reader *rd, bool *value);
cork_status cork_reader_read_float(cork_reader *rd, float *value);
cork_status cork_reader_read_double(cork_reader *rd, double *value);
const void *cork_reader_read_bytes(cork_reader *rd, uint32_t len);
cork_status cork_reader_read_string(cork_reader *rd, const char **str, uint32_t *len);
cork_reader cork_reader_slice(const cork_reader *rd, uint32_t len);
cork_status cork_reader_read_fixed32(cork_reader *rd, uint32_t *value);
cork_status cork_reader_read_fixed64(cork_reader *rd, uint64_t *value);
cork_status cork_reader_read_uint16(cork_reader *rd, uint16_t *value);
cork_status cork_reader_read_uint64(cork_reader *rd, uint64_t *value);
const uint8_t *cork_reader_current_ptr(const cork_reader *rd);

#ifdef __cplusplus
}
#endif

#endif
