#include "cork/stream.h"
#include "cork/compat.h"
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

cork_status cork_stream_read_line(cork_stream *st, char *buf, uint32_t buf_size) {
    if (!buf || buf_size == 0) return CORK_ERR_INVALID;
    uint32_t i = 0;
    while (i < buf_size - 1 && st->offset < st->size) {
        uint8_t c = st->data[st->offset++];
        if (c == '\n') { buf[i] = '\0'; return CORK_OK; }
        if (c == '\r') { buf[i] = '\0'; if (st->offset < st->size && st->data[st->offset] == '\n') st->offset++; return CORK_OK; }
        buf[i++] = (char)c;
    }
    buf[i] = '\0';
    return CORK_OK;
}

cork_status cork_stream_read_varint(cork_stream *st, uint64_t *value) {
    *value = 0;
    int shift = 0;
    while (1) {
        if (st->offset >= st->size) return CORK_ERR_TRUNCATED;
        uint8_t byte = st->data[st->offset++];
        *value |= ((uint64_t)(byte & 0x7F)) << shift;
        shift += 7;
        if (!(byte & 0x80)) break;
        if (shift >= 64) return CORK_ERR_OVERFLOW;
    }
    return CORK_OK;
}

cork_status cork_stream_read_byte(cork_stream *st, uint8_t *value) {
    if (st->offset >= st->size) return CORK_ERR_TRUNCATED;
    *value = st->data[st->offset++];
    return CORK_OK;
}

cork_status cork_stream_find(cork_stream *st, uint8_t byte, uint32_t *pos) {
    for (uint32_t i = st->offset; i < st->size; i++) {
        if (st->data[i] == byte) {
            if (pos) *pos = i;
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}

cork_status cork_stream_mark(cork_stream *st) {
    st->flags = st->offset;
    return CORK_OK;
}

cork_status cork_stream_reset_to_mark(cork_stream *st) {
    st->offset = st->flags;
    return CORK_OK;
}

bool cork_stream_is_eof(const cork_stream *st) {
    return st->offset >= st->size;
}

cork_status cork_stream_read_to_buffer(cork_stream *st, cork_buffer *buf, uint32_t len) {
    if (st->offset + len > st->size) return CORK_ERR_TRUNCATED;
    cork_status status = cork_buffer_write_bytes(buf, st->data + st->offset, len);
    if (status == CORK_OK) st->offset += len;
    return status;
}

cork_status cork_stream_read_fixed_bytes(cork_stream *st, void *buf, uint32_t len) {
    if (st->offset + len > st->size) return CORK_ERR_TRUNCATED;
    memcpy(buf, st->data + st->offset, len);
    st->offset += len;
    return CORK_OK;
}

cork_status cork_stream_skip_until(cork_stream *st, uint8_t delimiter, uint32_t *skipped) {
    uint32_t start = st->offset;
    while (st->offset < st->size && st->data[st->offset] != delimiter) st->offset++;
    if (skipped) *skipped = st->offset - start;
    if (st->offset < st->size) st->offset++;
    return st->offset <= st->size ? CORK_OK : CORK_ERR_TRUNCATED;
}

cork_status cork_stream_peek_ahead(cork_stream *st, uint8_t *buf, uint32_t len, uint32_t ahead) {
    uint32_t start = st->offset + ahead;
    if (start + len > st->size) return CORK_ERR_TRUNCATED;
    memcpy(buf, st->data + start, len);
    return CORK_OK;
}

uint32_t cork_stream_tell(const cork_stream *st) {
    return st->offset;
}

int cork_stream_memcmp(const cork_stream *a, const cork_stream *b) {
    uint32_t min = a->size < b->size ? a->size : b->size;
    int cmp = memcmp(a->data, b->data, min);
    if (cmp != 0) return cmp;
    if (a->size < b->size) return -1;
    if (a->size > b->size) return 1;
    return 0;
}

cork_status cork_stream_hexdump(const cork_stream *st, void (*print_fn)(const char *)) {
    if (!st || !print_fn) return CORK_ERR_INVALID;
    char buf[128];
    uint32_t pos = 0;
    for (uint32_t i = 0; i < st->size; i++) {
        uint8_t b = st->data[i];
        pos += cork_snprintf(buf + pos, sizeof(buf) - pos, "%02x ", b);
        if (pos > 60 || (i + 1) % 16 == 0) {
            print_fn(buf);
            print_fn("\n");
            pos = 0;
        }
    }
    if (pos > 0) { print_fn(buf); print_fn("\n"); }
    return CORK_OK;
}

cork_status cork_stream_skip_whitespace(cork_stream *st) {
    while (st->offset < st->size) {
        uint8_t c = st->data[st->offset];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
        st->offset++;
    }
    return CORK_OK;
}

cork_status cork_stream_read_until(cork_stream *st, uint8_t delimiter, cork_buffer *buf) {
    while (st->offset < st->size) {
        uint8_t c = st->data[st->offset];
        if (c == delimiter) { st->offset++; return CORK_OK; }
        cork_status status = cork_buffer_write_byte(buf, c);
        if (status != CORK_OK) return status;
        st->offset++;
    }
    return CORK_ERR_TRUNCATED;
}

cork_status cork_stream_copy_to(cork_stream *st, cork_buffer *buf, uint32_t len) {
    if (st->offset + len > st->size) return CORK_ERR_TRUNCATED;
    cork_status status = cork_buffer_write_bytes(buf, st->data + st->offset, len);
    if (status == CORK_OK) st->offset += len;
    return status;
}

cork_status cork_stream_find_reverse(cork_stream *st, uint8_t byte, uint32_t *pos) {
    for (uint32_t i = st->offset; i > 0; i--) {
        if (st->data[i - 1] == byte) {
            if (pos) *pos = i - 1;
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}

uint16_t cork_stream_read_uint16_be(cork_stream *st) {
    if (st->offset + 2 > st->size) return 0;
    uint16_t val = ((uint16_t)st->data[st->offset] << 8) | (uint16_t)st->data[st->offset + 1];
    st->offset += 2;
    return val;
}

uint32_t cork_stream_read_uint32_be(cork_stream *st) {
    if (st->offset + 4 > st->size) return 0;
    uint32_t val = ((uint32_t)st->data[st->offset] << 24) | ((uint32_t)st->data[st->offset + 1] << 16) |
                   ((uint32_t)st->data[st->offset + 2] << 8) | (uint32_t)st->data[st->offset + 3];
    st->offset += 4;
    return val;
}

uint64_t cork_stream_read_uint64_be(cork_stream *st) {
    if (st->offset + 8 > st->size) return 0;
    uint64_t val = 0;
    for (int i = 0; i < 8; i++) val = (val << 8) | st->data[st->offset + i];
    st->offset += 8;
    return val;
}

uint16_t cork_stream_read_uint16_le(cork_stream *st) {
    if (st->offset + 2 > st->size) return 0;
    uint16_t val = (uint16_t)st->data[st->offset] | ((uint16_t)st->data[st->offset + 1] << 8);
    st->offset += 2;
    return val;
}

uint32_t cork_stream_read_uint32_le(cork_stream *st) {
    if (st->offset + 4 > st->size) return 0;
    uint32_t val = (uint32_t)st->data[st->offset] | ((uint32_t)st->data[st->offset + 1] << 8) |
                   ((uint32_t)st->data[st->offset + 2] << 16) | ((uint32_t)st->data[st->offset + 3] << 24);
    st->offset += 4;
    return val;
}

uint64_t cork_stream_read_uint64_le(cork_stream *st) {
    if (st->offset + 8 > st->size) return 0;
    uint64_t val = 0;
    for (int i = 7; i >= 0; i--) val = (val << 8) | st->data[st->offset + i];
    st->offset += 8;
    return val;
}

cork_status cork_stream_write_to(cork_stream *st, cork_writer *wr) {
    while (st->offset < st->size) {
        uint32_t chunk = 64;
        if (st->offset + chunk > st->size) chunk = st->size - st->offset;
        cork_status status = cork_writer_write_raw_bytes(wr, st->data + st->offset, chunk);
        if (status != CORK_OK) return status;
        st->offset += chunk;
    }
    return CORK_OK;
}



/* end of stream.c */
