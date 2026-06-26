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

#ifdef __cplusplus
}
#endif

#endif
