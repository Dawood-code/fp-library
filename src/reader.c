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
