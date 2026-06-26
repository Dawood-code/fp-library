#include "cork/buffer.h"
#include <stdlib.h>
#include <string.h>

void cork_buffer_init(cork_buffer *buf) {
    buf->data = NULL;
    buf->offset = 0;
    buf->capacity = 0;
    buf->shadow_count = 0;
    buf->transaction_depth = 0;
    memset(buf->shadow_offsets, 0, sizeof(buf->shadow_offsets));
}

void cork_buffer_destroy(cork_buffer *buf) {
    free(buf->data);
    buf->data = NULL;
    buf->offset = 0;
    buf->capacity = 0;
}

cork_status cork_buffer_ensure_capacity(cork_buffer *buf, uint32_t additional) {
    uint32_t needed = buf->offset + additional;
    if (needed <= buf->capacity) return CORK_OK;

    uint32_t new_cap = buf->capacity ? buf->capacity : CORK_DEFAULT_BUF_SIZE;
    while (new_cap < needed) {
        new_cap *= 2;
    }

    uint8_t *new_data = (uint8_t *)realloc(buf->data, new_cap);
    if (!new_data) return CORK_ERR_NOMEM;

    buf->data = new_data;
    buf->capacity = new_cap;
    return CORK_OK;
}

cork_status cork_buffer_write_byte(cork_buffer *buf, uint8_t value) {
    cork_status status = cork_buffer_ensure_capacity(buf, 1);
    if (status != CORK_OK) return status;
    buf->data[buf->offset++] = value;
    return CORK_OK;
}

cork_status cork_buffer_write_bytes(cork_buffer *buf, const void *data, uint32_t length) {
    cork_status status = cork_buffer_ensure_capacity(buf, length);
    if (status != CORK_OK) return status;
    memcpy(buf->data + buf->offset, data, length);
    buf->offset += length;
    return CORK_OK;
}

cork_status cork_buffer_write_uint32(cork_buffer *buf, uint32_t value) {
    cork_status status = cork_buffer_ensure_capacity(buf, 4);
    if (status != CORK_OK) return status;
    buf->data[buf->offset++] = (uint8_t)(value & 0xFF);
    buf->data[buf->offset++] = (uint8_t)((value >> 8) & 0xFF);
    buf->data[buf->offset++] = (uint8_t)((value >> 16) & 0xFF);
    buf->data[buf->offset++] = (uint8_t)((value >> 24) & 0xFF);
    return CORK_OK;
}

cork_status cork_buffer_write_varint(cork_buffer *buf, uint64_t value) {
    do {
        uint8_t byte = value & 0x7F;
        value >>= 7;
        if (value) byte |= 0x80;
        cork_status status = cork_buffer_write_byte(buf, byte);
        if (status != CORK_OK) return status;
    } while (value);
    return CORK_OK;
}

cork_status cork_buffer_skip(cork_buffer *buf, uint32_t count) {
    cork_status status = cork_buffer_ensure_capacity(buf, count);
    if (status != CORK_OK) return status;
    memset(buf->data + buf->offset, 0, count);
    buf->offset += count;
    return CORK_OK;
}

uint32_t cork_buffer_remaining(const cork_buffer *buf) {
    return buf->capacity - buf->offset;
}

cork_status cork_buffer_reserve(cork_buffer *buf, uint32_t capacity) {
    if (capacity <= buf->capacity) return CORK_OK;
    uint8_t *new_data = (uint8_t *)realloc(buf->data, capacity);
    if (!new_data) return CORK_ERR_NOMEM;
    buf->data = new_data;
    buf->capacity = capacity;
    return CORK_OK;
}

void cork_buffer_clear(cork_buffer *buf) {
    buf->offset = 0;
    buf->shadow_count = 0;
}

void cork_buffer_push_shadow(cork_buffer *buf) {
    if (buf->shadow_count < CORK_SHADOW_SLOTS) {
        buf->shadow_offsets[buf->shadow_count] = buf->offset;
        buf->shadow_count++;
    }
    buf->transaction_depth++;
}

cork_status cork_buffer_pop_shadow(cork_buffer *buf) {
    if (buf->transaction_depth == 0) return CORK_ERR_STATE;
    buf->transaction_depth--;
    if (buf->shadow_count > 0) {
        buf->shadow_count--;
        buf->offset = buf->shadow_offsets[buf->shadow_count];
    }
    return CORK_OK;
}
