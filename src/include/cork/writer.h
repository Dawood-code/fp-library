#ifndef CORK_WRITER_H
#define CORK_WRITER_H

#include "cork/types.h"
#include "cork/buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    cork_buffer *buf;
    uint32_t depth;
    uint32_t field_count;
} cork_writer;

void cork_writer_init(cork_writer *wr, cork_buffer *buf);
cork_status cork_writer_write_tag(cork_writer *wr, uint32_t field_number, uint32_t wire_type);
cork_status cork_writer_write_varint(cork_writer *wr, uint32_t field_number, uint64_t value);
cork_status cork_writer_write_fixed32(cork_writer *wr, uint32_t field_number, uint32_t value);
cork_status cork_writer_write_bytes(cork_writer *wr, uint32_t field_number, const void *data, uint32_t length);
cork_status cork_writer_write_message_begin(cork_writer *wr, uint32_t field_number, uint32_t *start_offset);
cork_status cork_writer_write_message_end(cork_writer *wr, uint32_t start_offset);

#ifdef __cplusplus
}
#endif

#endif
