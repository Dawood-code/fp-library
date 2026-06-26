#include "cork/writer.h"
#include <string.h>

void cork_writer_init(cork_writer *wr, cork_buffer *buf) {
    wr->buf = buf;
    wr->depth = 0;
    wr->field_count = 0;
}

cork_status cork_writer_write_tag(cork_writer *wr, uint32_t field_number, uint32_t wire_type) {
    return cork_buffer_write_varint(wr->buf, ((uint64_t)field_number << 3) | wire_type);
}

cork_status cork_writer_write_varint(cork_writer *wr, uint32_t field_number, uint64_t value) {
    cork_status status = cork_writer_write_tag(wr, field_number, CORK_WIRE_VARINT);
    if (status != CORK_OK) return status;
    return cork_buffer_write_varint(wr->buf, value);
}

cork_status cork_writer_write_fixed32(cork_writer *wr, uint32_t field_number, uint32_t value) {
    cork_status status = cork_writer_write_tag(wr, field_number, CORK_WIRE_FIXED32);
    if (status != CORK_OK) return status;
    return cork_buffer_write_uint32(wr->buf, value);
}

cork_status cork_writer_write_bytes(cork_writer *wr, uint32_t field_number, const void *data, uint32_t length) {
    cork_status status = cork_writer_write_tag(wr, field_number, CORK_WIRE_LENGTH);
    if (status != CORK_OK) return status;
    status = cork_buffer_write_varint(wr->buf, length);
    if (status != CORK_OK) return status;
    return cork_buffer_write_bytes(wr->buf, data, length);
}

cork_status cork_writer_write_message_begin(cork_writer *wr, uint32_t field_number, uint32_t *start_offset) {
    cork_status status = cork_writer_write_tag(wr, field_number, CORK_WIRE_LENGTH);
    if (status != CORK_OK) return status;
    *start_offset = wr->buf->offset;
    cork_buffer_write_varint(wr->buf, 0);
    wr->depth++;
    return CORK_OK;
}

cork_status cork_writer_write_message_end(cork_writer *wr, uint32_t start_offset) {
    uint32_t message_end = wr->buf->offset;
    uint32_t message_size = message_end - (start_offset + 1);
    uint32_t saved_offset = wr->buf->offset;
    wr->buf->offset = start_offset;
    cork_buffer_write_varint(wr->buf, message_size);
    wr->buf->offset = saved_offset;
    wr->depth--;
    return CORK_OK;
}

cork_status cork_writer_write_fixed64(cork_writer *wr, uint32_t field_number, uint64_t value) {
    cork_status status = cork_writer_write_tag(wr, field_number, CORK_WIRE_FIXED64);
    if (status != CORK_OK) return status;
    return cork_buffer_write_uint64(wr->buf, value);
}

cork_status cork_writer_write_float(cork_writer *wr, uint32_t field_number, float value) {
    cork_status status = cork_writer_write_tag(wr, field_number, CORK_WIRE_FIXED32);
    if (status != CORK_OK) return status;
    return cork_buffer_write_float(wr->buf, value);
}

cork_status cork_writer_write_double(cork_writer *wr, uint32_t field_number, double value) {
    cork_status status = cork_writer_write_tag(wr, field_number, CORK_WIRE_FIXED64);
    if (status != CORK_OK) return status;
    return cork_buffer_write_double(wr->buf, value);
}

cork_status cork_writer_write_bool(cork_writer *wr, uint32_t field_number, bool value) {
    return cork_writer_write_varint(wr, field_number, value ? 1 : 0);
}

cork_status cork_writer_write_string(cork_writer *wr, uint32_t field_number, const char *str) {
    if (!str) return cork_writer_write_bytes(wr, field_number, "", 0);
    return cork_writer_write_bytes(wr, field_number, str, (uint32_t)strlen(str));
}

cork_status cork_writer_write_string_len(cork_writer *wr, uint32_t field_number, const char *str, uint32_t len) {
    return cork_writer_write_bytes(wr, field_number, str, len);
}

cork_status cork_writer_write_resource_ref(cork_writer *wr, uint32_t field_number, cork_resource_id rid) {
    return cork_writer_write_varint(wr, field_number, rid);
}

cork_status cork_writer_write_tag_only(cork_writer *wr, uint32_t field_number, uint32_t wire_type) {
    return cork_writer_write_tag(wr, field_number, wire_type);
}

cork_status cork_writer_write_raw_bytes(cork_writer *wr, const void *data, uint32_t length) {
    return cork_buffer_write_bytes(wr->buf, data, length);
}

uint32_t cork_writer_offset(const cork_writer *wr) {
    return wr->buf->offset;
}

cork_status cork_writer_patch_size(cork_writer *wr, uint32_t offset, uint32_t size) {
    uint32_t saved = wr->buf->offset;
    wr->buf->offset = offset;
    cork_buffer_write_varint(wr->buf, size);
    wr->buf->offset = saved;
    return CORK_OK;
}

cork_status cork_writer_write_enum(cork_writer *wr, uint32_t field_number, uint32_t enum_value) {
    return cork_writer_write_varint(wr, field_number, enum_value);
}

cork_status cork_writer_write_int32(cork_writer *wr, uint32_t field_number, int32_t value) {
    return cork_writer_write_varint(wr, field_number, (uint64_t)(int64_t)value);
}

cork_status cork_writer_write_sint32(cork_writer *wr, uint32_t field_number, int32_t value) {
    uint64_t encoded = ((uint64_t)value << 1) ^ ((uint64_t)value >> 31);
    return cork_writer_write_varint(wr, field_number, encoded);
}

cork_status cork_writer_write_uint32(cork_writer *wr, uint32_t field_number, uint32_t value) {
    return cork_writer_write_varint(wr, field_number, value);
}

cork_status cork_writer_write_int64(cork_writer *wr, uint32_t field_number, int64_t value) {
    return cork_writer_write_varint(wr, field_number, (uint64_t)value);
}

cork_status cork_writer_write_uint64(cork_writer *wr, uint32_t field_number, uint64_t value) {
    return cork_writer_write_varint(wr, field_number, value);
}

cork_status cork_writer_begin_group(cork_writer *wr, uint32_t field_number) {
    uint32_t dummy;
    return cork_writer_write_message_begin(wr, field_number, &dummy);
}

cork_status cork_writer_end_group(cork_writer *wr) {
    wr->depth--;
    return CORK_OK;
}

cork_status cork_writer_write_null_field(cork_writer *wr, uint32_t field_number) {
    (void)field_number;
    (void)wr;
    return CORK_OK;
}

cork_status cork_writer_write_defaults(cork_writer *wr, const cork_schema *schema) {
    for (uint32_t i = 0; i < schema->field_count; i++) {
        const cork_field_def *def = &schema->fields[i];
        cork_writer_write_varint(wr, def->field_number, 0);
    }
    return CORK_OK;
}

cork_status cork_writer_flush(cork_writer *wr) {
    (void)wr;
    return CORK_OK;
}

cork_status cork_writer_copy_from(cork_writer *wr, const cork_buffer *src, uint32_t offset, uint32_t len) {
    if (offset + len > src->offset) return CORK_ERR_BOUNDS;
    return cork_buffer_write_bytes(wr->buf, src->data + offset, len);
}

cork_status cork_writer_skip(cork_writer *wr, uint32_t count) {
    const uint8_t zeros[16] = {0};
    while (count > 0) {
        uint32_t chunk = count > 16 ? 16 : count;
        cork_status status = cork_buffer_write_bytes(wr->buf, zeros, chunk);
        if (status != CORK_OK) return status;
        count -= chunk;
    }
    return CORK_OK;
}

cork_status cork_writer_reserve(cork_writer *wr, uint32_t count) {
    return cork_writer_skip(wr, count);
}

cork_status cork_writer_commit(cork_writer *wr, uint32_t count) {
    (void)count;
    (void)wr;
    return CORK_OK;
}

cork_status cork_writer_set_offset(cork_writer *wr, uint32_t offset) {
    if (offset > wr->buf->offset) return CORK_ERR_BOUNDS;
    wr->buf->offset = offset;
    return CORK_OK;
}

uint32_t cork_writer_get_depth(const cork_writer *wr) {
    return wr->depth;
}

cork_status cork_writer_pad(cork_writer *wr, uint32_t alignment) {
    uint32_t current = wr->buf->offset;
    uint32_t remainder = current % alignment;
    if (remainder == 0) return CORK_OK;
    uint32_t pad = alignment - remainder;
    return cork_writer_skip(wr, pad);
}

cork_status cork_writer_write_raw_varint(cork_writer *wr, uint64_t value) {
    return cork_buffer_write_varint(wr->buf, value);
}

cork_status cork_writer_write_raw_fixed32(cork_writer *wr, uint32_t value) {
    return cork_buffer_write_uint32(wr->buf, value);
}

cork_status cork_writer_write_raw_fixed64(cork_writer *wr, uint64_t value) {
    return cork_buffer_write_uint64(wr->buf, value);
}

cork_status cork_writer_write_sfixed32(cork_writer *wr, uint32_t field_number, int32_t value) {
    uint32_t tmp;
    memcpy(&tmp, &value, 4);
    return cork_writer_write_fixed32(wr, field_number, tmp);
}

cork_status cork_writer_write_sfixed64(cork_writer *wr, uint32_t field_number, int64_t value) {
    uint64_t tmp;
    memcpy(&tmp, &value, 8);
    return cork_writer_write_fixed64(wr, field_number, tmp);
}

static const cork_writer_ops default_writer_ops = {
    cork_writer_write_tag,
    cork_writer_write_varint,
    cork_writer_write_fixed32,
    cork_writer_write_fixed64,
    cork_writer_write_bytes,
    cork_writer_write_message_begin,
    cork_writer_write_message_end
};

void cork_writer_set_ops(cork_writer *wr, const cork_writer_ops *ops) {
    (void)wr; (void)ops;
}

cork_status cork_writer_write_null(cork_writer *wr) {
    (void)wr;
    return CORK_OK;
}

cork_status cork_writer_begin_message(cork_writer *wr, uint32_t field_number) {
    uint32_t start;
    return cork_writer_write_message_begin(wr, field_number, &start);
}

cork_status cork_writer_end_message(cork_writer *wr) {
    return cork_writer_write_message_end(wr, 0);
}

cork_status cork_writer_write_short_bytes(cork_writer *wr, uint32_t field_number, const void *data, uint32_t len) {
    return cork_writer_write_bytes(wr, field_number, data, len);
}

uint32_t cork_writer_depth(const cork_writer *wr) {
    return wr->depth;
}

cork_status cork_writer_begin_length_delimited(cork_writer *wr, uint32_t field_number) {
    uint32_t dummy;
    return cork_writer_write_message_begin(wr, field_number, &dummy);
}

cork_status cork_writer_end_length_delimited(cork_writer *wr) {
    wr->depth--;
    return CORK_OK;
}
