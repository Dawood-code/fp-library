#ifndef CORK_WRITER_H
#define CORK_WRITER_H

#include "cork/types.h"
#include "cork/buffer.h"
#include "cork/schema.h"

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

cork_status cork_writer_write_fixed64(cork_writer *wr, uint32_t field_number, uint64_t value);
cork_status cork_writer_write_float(cork_writer *wr, uint32_t field_number, float value);
cork_status cork_writer_write_double(cork_writer *wr, uint32_t field_number, double value);
cork_status cork_writer_write_bool(cork_writer *wr, uint32_t field_number, bool value);
cork_status cork_writer_write_string(cork_writer *wr, uint32_t field_number, const char *str);
cork_status cork_writer_write_string_len(cork_writer *wr, uint32_t field_number, const char *str, uint32_t len);
cork_status cork_writer_write_resource_ref(cork_writer *wr, uint32_t field_number, cork_resource_id rid);
cork_status cork_writer_write_tag_only(cork_writer *wr, uint32_t field_number, uint32_t wire_type);
cork_status cork_writer_write_raw_bytes(cork_writer *wr, const void *data, uint32_t length);
uint32_t cork_writer_offset(const cork_writer *wr);
cork_status cork_writer_patch_size(cork_writer *wr, uint32_t offset, uint32_t size);
cork_status cork_writer_write_enum(cork_writer *wr, uint32_t field_number, uint32_t enum_value);
cork_status cork_writer_write_int32(cork_writer *wr, uint32_t field_number, int32_t value);
cork_status cork_writer_write_sint32(cork_writer *wr, uint32_t field_number, int32_t value);
cork_status cork_writer_write_uint32(cork_writer *wr, uint32_t field_number, uint32_t value);
cork_status cork_writer_write_int64(cork_writer *wr, uint32_t field_number, int64_t value);
cork_status cork_writer_write_uint64(cork_writer *wr, uint32_t field_number, uint64_t value);
cork_status cork_writer_begin_group(cork_writer *wr, uint32_t field_number);
cork_status cork_writer_end_group(cork_writer *wr);
cork_status cork_writer_write_null_field(cork_writer *wr, uint32_t field_number);
cork_status cork_writer_write_defaults(cork_writer *wr, const cork_schema *schema);
cork_status cork_writer_flush(cork_writer *wr);
cork_status cork_writer_copy_from(cork_writer *wr, const cork_buffer *src, uint32_t offset, uint32_t len);
cork_status cork_writer_skip(cork_writer *wr, uint32_t count);
cork_status cork_writer_reserve(cork_writer *wr, uint32_t count);
cork_status cork_writer_commit(cork_writer *wr, uint32_t count);
cork_status cork_writer_set_offset(cork_writer *wr, uint32_t offset);
uint32_t cork_writer_get_depth(const cork_writer *wr);
cork_status cork_writer_pad(cork_writer *wr, uint32_t alignment);
cork_status cork_writer_write_raw_varint(cork_writer *wr, uint64_t value);
cork_status cork_writer_write_raw_fixed32(cork_writer *wr, uint32_t value);
cork_status cork_writer_write_raw_fixed64(cork_writer *wr, uint64_t value);

#ifdef __cplusplus
}
#endif

#endif



/* end of writer.h */
