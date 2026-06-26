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
