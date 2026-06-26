#include "cork/stream.h"
#include <string.h>

cork_status cork_stream_init(cork_stream *st, const void *data, uint32_t size) {
    st->type = CORK_STREAM_BUFFER;
    st->data = (const uint8_t *)data;
    st->size = size;
    st->offset = 0;
    st->session_id = 0;
    st->flags = 0;
    return CORK_OK;
}

cork_status cork_stream_read(cork_stream *st, void *buf, uint32_t len) {
    if (st->offset + len > st->size) return CORK_ERR_TRUNCATED;
    memcpy(buf, st->data + st->offset, len);
    st->offset += len;
    return CORK_OK;
}

cork_status cork_stream_read_uint32(cork_stream *st, uint32_t *value) {
    if (st->offset + 4 > st->size) return CORK_ERR_TRUNCATED;
    *value = (uint32_t)st->data[st->offset] |
             ((uint32_t)st->data[st->offset + 1] << 8) |
             ((uint32_t)st->data[st->offset + 2] << 16) |
             ((uint32_t)st->data[st->offset + 3] << 24);
    st->offset += 4;
    return CORK_OK;
}

cork_status cork_stream_peek(cork_stream *st, uint8_t *value) {
    if (st->offset >= st->size) return CORK_ERR_TRUNCATED;
    *value = st->data[st->offset];
    return CORK_OK;
}

cork_status cork_stream_skip(cork_stream *st, uint32_t count) {
    if (st->offset + count > st->size) return CORK_ERR_TRUNCATED;
    st->offset += count;
    return CORK_OK;
}

bool cork_stream_has_data(const cork_stream *st) {
    return st->offset < st->size;
}

uint32_t cork_stream_remaining(const cork_stream *st) {
    if (st->offset >= st->size) return 0;
    return st->size - st->offset;
}
