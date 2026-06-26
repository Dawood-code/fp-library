#include "cork/reader.h"
#include <string.h>

void cork_reader_init(cork_reader *rd, const void *data, uint32_t size) {
    rd->data = (const uint8_t *)data;
    rd->size = size;
    rd->offset = 0;
}

cork_status cork_reader_read_byte(cork_reader *rd, uint8_t *value) {
    if (rd->offset >= rd->size) return CORK_ERR_TRUNCATED;
    *value = rd->data[rd->offset++];
    return CORK_OK;
}

cork_status cork_reader_read_bytes(cork_reader *rd, uint32_t len, const void **out) {
    if (rd->offset + len > rd->size) return CORK_ERR_TRUNCATED;
    *out = rd->data + rd->offset;
    rd->offset += len;
    return CORK_OK;
}

cork_status cork_reader_read_bytes_fast(cork_reader *rd, uint32_t len, const void **out) {
    *out = rd->data + rd->offset;
    rd->offset += len;
    return CORK_OK;
}

cork_status cork_reader_read_varint(cork_reader *rd, uint64_t *value) {
    *value = 0;
    int shift = 0;
    while (1) {
        if (rd->offset >= rd->size) return CORK_ERR_TRUNCATED;
        uint8_t byte = rd->data[rd->offset++];
        *value |= ((uint64_t)(byte & 0x7F)) << shift;
        shift += 7;
        if (!(byte & 0x80)) break;
        if (shift >= 64) return CORK_ERR_OVERFLOW;
    }
    return CORK_OK;
}

cork_status cork_reader_read_fixed32(cork_reader *rd, uint32_t *value) {
    if (rd->offset + 4 > rd->size) return CORK_ERR_TRUNCATED;
    *value = (uint32_t)rd->data[rd->offset] |
             ((uint32_t)rd->data[rd->offset + 1] << 8) |
             ((uint32_t)rd->data[rd->offset + 2] << 16) |
             ((uint32_t)rd->data[rd->offset + 3] << 24);
    rd->offset += 4;
    return CORK_OK;
}

cork_status cork_reader_skip(cork_reader *rd, uint32_t count) {
    if (rd->offset + count > rd->size) return CORK_ERR_TRUNCATED;
    rd->offset += count;
    return CORK_OK;
}

cork_status cork_reader_skip_field(cork_reader *rd, uint32_t wire_type) {
    switch (wire_type) {
        case CORK_WIRE_VARINT: {
            uint8_t byte;
            do {
                cork_status status = cork_reader_read_byte(rd, &byte);
                if (status != CORK_OK) return status;
            } while (byte & 0x80);
            return CORK_OK;
        }
        case CORK_WIRE_FIXED64:
            return cork_reader_skip(rd, 8);
        case CORK_WIRE_LENGTH: {
            uint64_t len;
            cork_status status = cork_reader_read_varint(rd, &len);
            if (status != CORK_OK) return status;
            return cork_reader_skip(rd, (uint32_t)len);
        }
        case CORK_WIRE_FIXED32:
            return cork_reader_skip(rd, 4);
        default:
            return CORK_ERR_CORRUPT;
    }
}

uint32_t cork_reader_remaining(const cork_reader *rd) {
    if (rd->offset >= rd->size) return 0;
    return rd->size - rd->offset;
}

cork_reader cork_reader_slice(cork_reader *rd, uint32_t length) {
    cork_reader sub;
    sub.data = rd->data + rd->offset;
    sub.size = length;
    sub.offset = 0;
    rd->offset += length;
    return sub;
}

cork_status cork_reader_skip_to(cork_reader *rd, uint32_t target_offset) {
    if (target_offset > rd->size) return CORK_ERR_TRUNCATED;
    rd->offset = target_offset;
    return CORK_OK;
}

cork_status cork_reader_find(cork_reader *rd, const uint8_t *pattern, uint32_t pattern_len, uint32_t *pos) {
    if (!pattern || pattern_len == 0 || pattern_len > rd->size - rd->offset) return CORK_ERR_NOT_FOUND;
    for (uint32_t i = rd->offset; i <= rd->size - pattern_len; i++) {
        if (memcmp(rd->data + i, pattern, pattern_len) == 0) {
            if (pos) *pos = i;
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}

cork_status cork_reader_peek(cork_reader *rd, uint8_t *value, uint32_t ahead) {
    uint32_t idx = rd->offset + ahead;
    if (idx >= rd->size) return CORK_ERR_TRUNCATED;
    *value = rd->data[idx];
    return CORK_OK;
}

cork_status cork_reader_read_string(cork_reader *rd, char *buf, uint32_t buf_size) {
    if (!buf || buf_size == 0) return CORK_ERR_INVALID;
    uint32_t i;
    for (i = 0; i < buf_size - 1 && rd->offset < rd->size; i++) {
        buf[i] = (char)rd->data[rd->offset++];
        if (buf[i] == '\0') return CORK_OK;
    }
    buf[i] = '\0';
    return rd->offset >= rd->size ? CORK_ERR_TRUNCATED : CORK_OK;
}

cork_status cork_reader_read_line(cork_reader *rd, char *buf, uint32_t buf_size) {
    if (!buf || buf_size == 0) return CORK_ERR_INVALID;
    uint32_t i;
    for (i = 0; i < buf_size - 1 && rd->offset < rd->size; i++) {
        uint8_t c = rd->data[rd->offset++];
        if (c == '\n') { buf[i] = '\0'; return CORK_OK; }
        if (c == '\r') {
            if (rd->offset < rd->size && rd->data[rd->offset] == '\n') rd->offset++;
            buf[i] = '\0';
            return CORK_OK;
        }
        buf[i] = (char)c;
    }
    buf[i] = '\0';
    return CORK_OK;
}

cork_status cork_reader_read_until(cork_reader *rd, uint8_t delimiter, const void **out, uint32_t *len) {
    uint32_t start = rd->offset;
    while (rd->offset < rd->size && rd->data[rd->offset] != delimiter) rd->offset++;
    if (len) *len = rd->offset - start;
    if (out) *out = rd->data + start;
    if (rd->offset < rd->size) rd->offset++;
    return CORK_OK;
}

cork_status cork_reader_read_varint32(cork_reader *rd, uint32_t *value) {
    uint64_t v;
    cork_status status = cork_reader_read_varint(rd, &v);
    if (status != CORK_OK) return status;
    *value = (uint32_t)v;
    return CORK_OK;
}

cork_status cork_reader_read_varint64(cork_reader *rd, uint64_t *value) {
    return cork_reader_read_varint(rd, value);
}

cork_status cork_reader_read_svarint(cork_reader *rd, int64_t *value) {
    uint64_t raw;
    cork_status status = cork_reader_read_varint(rd, &raw);
    if (status != CORK_OK) return status;
    *value = (raw >> 1) ^ -(int64_t)(raw & 1);
    return CORK_OK;
}

bool cork_reader_is_eof(const cork_reader *rd) {
    return rd->offset >= rd->size;
}

uint32_t cork_reader_tell(const cork_reader *rd) {
    return rd->offset;
}

cork_status cork_reader_seek(cork_reader *rd, uint32_t offset) {
    if (offset > rd->size) return CORK_ERR_TRUNCATED;
    rd->offset = offset;
    return CORK_OK;
}

cork_status cork_reader_align(cork_reader *rd, uint32_t alignment) {
    if (alignment == 0) return CORK_ERR_INVALID;
    uint32_t mod = rd->offset % alignment;
    if (mod == 0) return CORK_OK;
    uint32_t skip = alignment - mod;
    return cork_reader_skip(rd, skip);
}

void cork_reader_rewind(cork_reader *rd) {
    rd->offset = 0;
}

cork_status cork_reader_read_tag(cork_reader *rd, uint32_t *field_number, uint32_t *wire_type) {
    uint64_t tag;
    cork_status status = cork_reader_read_varint(rd, &tag);
    if (status != CORK_OK) return status;
    *field_number = (uint32_t)(tag >> 3);
    *wire_type = (uint32_t)(tag & 0x07);
    return CORK_OK;
}

cork_status cork_reader_skip_field(cork_reader *rd, uint32_t wire_type) {
    switch (wire_type) {
        case CORK_WIRE_VARINT: {
            uint64_t tmp;
            return cork_reader_read_varint(rd, &tmp);
        }
        case CORK_WIRE_FIXED64:
            return cork_reader_skip(rd, 8);
        case CORK_WIRE_LENGTH: {
            uint64_t len;
            cork_status status = cork_reader_read_varint(rd, &len);
            if (status != CORK_OK) return status;
            return cork_reader_skip(rd, (uint32_t)len);
        }
        case CORK_WIRE_FIXED32:
            return cork_reader_skip(rd, 4);
        default:
            return CORK_ERR_INVALID;
    }
}

cork_status cork_reader_read_int32(cork_reader *rd, int32_t *value) {
    uint64_t raw;
    cork_status status = cork_reader_read_varint(rd, &raw);
    if (status != CORK_OK) return status;
    *value = (int32_t)raw;
    return CORK_OK;
}

cork_status cork_reader_read_uint32(cork_reader *rd, uint32_t *value) {
    uint64_t raw;
    cork_status status = cork_reader_read_varint(rd, &raw);
    if (status != CORK_OK) return status;
    *value = (uint32_t)raw;
    return CORK_OK;
}

cork_status cork_reader_read_int64(cork_reader *rd, int64_t *value) {
    uint64_t raw;
    cork_status status = cork_reader_read_varint(rd, &raw);
    if (status != CORK_OK) return status;
    *value = (int64_t)raw;
    return CORK_OK;
}

cork_status cork_reader_read_bool(cork_reader *rd, bool *value) {
    uint64_t raw;
    cork_status status = cork_reader_read_varint(rd, &raw);
    if (status != CORK_OK) return status;
    *value = (raw != 0);
    return CORK_OK;
}

cork_status cork_reader_read_float(cork_reader *rd, float *value) {
    if (rd->offset + 4 > rd->size) return CORK_ERR_TRUNCATED;
    memcpy(value, rd->data + rd->offset, 4);
    rd->offset += 4;
    return CORK_OK;
}

cork_status cork_reader_read_double(cork_reader *rd, double *value) {
    if (rd->offset + 8 > rd->size) return CORK_ERR_TRUNCATED;
    memcpy(value, rd->data + rd->offset, 8);
    rd->offset += 8;
    return CORK_OK;
}

const void *cork_reader_read_bytes(cork_reader *rd, uint32_t len) {
    if (rd->offset + len > rd->size) return NULL;
    const void *ptr = rd->data + rd->offset;
    rd->offset += len;
    return ptr;
}

cork_status cork_reader_read_string(cork_reader *rd, const char **str, uint32_t *len) {
    uint64_t str_len;
    cork_status status = cork_reader_read_varint(rd, &str_len);
    if (status != CORK_OK) return status;
    if (rd->offset + (uint32_t)str_len > rd->size) return CORK_ERR_TRUNCATED;
    *str = (const char *)(rd->data + rd->offset);
    *len = (uint32_t)str_len;
    rd->offset += (uint32_t)str_len;
    return CORK_OK;
}

cork_reader cork_reader_slice(const cork_reader *rd, uint32_t len) {
    cork_reader sub;
    sub.data = rd->data + rd->offset;
    sub.size = len;
    sub.offset = 0;
    sub.flags = 0;
    return sub;
}

cork_status cork_reader_read_fixed32(cork_reader *rd, uint32_t *value) {
    float f;
    cork_status status = cork_reader_read_float(rd, &f);
    if (status != CORK_OK) return status;
    memcpy(value, &f, 4);
    return CORK_OK;
}

cork_status cork_reader_read_fixed64(cork_reader *rd, uint64_t *value) {
    double d;
    cork_status status = cork_reader_read_double(rd, &d);
    if (status != CORK_OK) return status;
    memcpy(value, &d, 8);
    return CORK_OK;
}

cork_status cork_reader_read_uint16(cork_reader *rd, uint16_t *value) {
    if (rd->offset + 2 > rd->size) return CORK_ERR_TRUNCATED;
    *value = (uint16_t)rd->data[rd->offset] | ((uint16_t)rd->data[rd->offset + 1] << 8);
    rd->offset += 2;
    return CORK_OK;
}

cork_status cork_reader_read_uint64(cork_reader *rd, uint64_t *value) {
    return cork_reader_read_varint(rd, value);
}

const uint8_t *cork_reader_current_ptr(const cork_reader *rd) {
    return rd->data + rd->offset;
}
