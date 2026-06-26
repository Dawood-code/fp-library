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

void cork_buffer_advance(cork_buffer *buf, uint32_t count) {
    if (buf->offset + count > buf->capacity) {
        cork_buffer_ensure_capacity(buf, count);
    }
    buf->offset += count;
}

cork_status cork_buffer_fill(cork_buffer *buf, uint8_t value, uint32_t count) {
    cork_status status = cork_buffer_ensure_capacity(buf, count);
    if (status != CORK_OK) return status;
    memset(buf->data + buf->offset, value, count);
    buf->offset += count;
    return CORK_OK;
}

cork_status cork_buffer_insert(cork_buffer *buf, uint32_t pos, const void *data, uint32_t length) {
    if (pos > buf->offset) return CORK_ERR_BOUNDS;
    uint32_t tail = buf->offset - pos;
    cork_status status = cork_buffer_ensure_capacity(buf, length);
    if (status != CORK_OK) return status;
    memmove(buf->data + pos + length, buf->data + pos, tail);
    if (data) memcpy(buf->data + pos, data, length);
    buf->offset += length;
    return CORK_OK;
}

cork_status cork_buffer_delete(cork_buffer *buf, uint32_t pos, uint32_t length) {
    if (pos + length > buf->offset) return CORK_ERR_BOUNDS;
    uint32_t tail = buf->offset - (pos + length);
    memmove(buf->data + pos, buf->data + pos + length, tail);
    buf->offset -= length;
    return CORK_OK;
}

cork_status cork_buffer_replace(cork_buffer *buf, uint32_t pos, uint32_t old_len, const void *data, uint32_t new_len) {
    if (pos + old_len > buf->offset) return CORK_ERR_BOUNDS;
    if (new_len > old_len) {
        cork_status status = cork_buffer_ensure_capacity(buf, new_len - old_len);
        if (status != CORK_OK) return status;
    }
    uint32_t tail = buf->offset - (pos + old_len);
    memmove(buf->data + pos + new_len, buf->data + pos + old_len, tail);
    if (data) memcpy(buf->data + pos, data, new_len);
    buf->offset = buf->offset - old_len + new_len;
    return CORK_OK;
}

cork_status cork_buffer_write_uint16(cork_buffer *buf, uint16_t value) {
    cork_status status = cork_buffer_ensure_capacity(buf, 2);
    if (status != CORK_OK) return status;
    buf->data[buf->offset++] = (uint8_t)(value & 0xFF);
    buf->data[buf->offset++] = (uint8_t)((value >> 8) & 0xFF);
    return CORK_OK;
}

cork_status cork_buffer_write_uint64(cork_buffer *buf, uint64_t value) {
    cork_status status = cork_buffer_ensure_capacity(buf, 8);
    if (status != CORK_OK) return status;
    for (int i = 0; i < 8; i++) {
        buf->data[buf->offset++] = (uint8_t)(value >> (i * 8));
    }
    return CORK_OK;
}

cork_status cork_buffer_write_float(cork_buffer *buf, float value) {
    uint32_t tmp;
    memcpy(&tmp, &value, 4);
    return cork_buffer_write_uint32(buf, tmp);
}

cork_status cork_buffer_write_double(cork_buffer *buf, double value) {
    uint64_t tmp;
    memcpy(&tmp, &value, 8);
    return cork_buffer_write_uint64(buf, tmp);
}

cork_status cork_buffer_write_string(cork_buffer *buf, const char *str) {
    if (!str) return CORK_OK;
    return cork_buffer_write_bytes(buf, str, (uint32_t)strlen(str));
}

uint32_t cork_buffer_read_uint32(const cork_buffer *buf, uint32_t pos) {
    if (pos + 4 > buf->offset) return 0;
    return (uint32_t)buf->data[pos] |
           ((uint32_t)buf->data[pos + 1] << 8) |
           ((uint32_t)buf->data[pos + 2] << 16) |
           ((uint32_t)buf->data[pos + 3] << 24);
}

void cork_buffer_swap(cork_buffer *a, cork_buffer *b) {
    cork_buffer tmp = *a;
    *a = *b;
    *b = tmp;
}

cork_status cork_buffer_copy(cork_buffer *dst, const cork_buffer *src) {
    cork_buffer_clear(dst);
    return cork_buffer_write_bytes(dst, src->data, src->offset);
}

bool cork_buffer_equal(const cork_buffer *a, const cork_buffer *b) {
    if (a->offset != b->offset) return false;
    if (a->offset == 0) return true;
    return memcmp(a->data, b->data, a->offset) == 0;
}

cork_status cork_buffer_append_char(cork_buffer *buf, char c) {
    return cork_buffer_write_byte(buf, (uint8_t)c);
}

cork_status cork_buffer_append_int(cork_buffer *buf, int64_t val) {
    char tmp[32];
    int n = cork_snprintf(tmp, sizeof(tmp), "%lld", (long long)val);
    return cork_buffer_write_bytes(buf, tmp, (uint32_t)n);
}

cork_status cork_buffer_append_uint(cork_buffer *buf, uint64_t val) {
    char tmp[32];
    int n = cork_snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)val);
    return cork_buffer_write_bytes(buf, tmp, (uint32_t)n);
}

cork_status cork_buffer_append_float(cork_buffer *buf, double val) {
    char tmp[64];
    int n = cork_snprintf(tmp, sizeof(tmp), "%g", val);
    return cork_buffer_write_bytes(buf, tmp, (uint32_t)n);
}

cork_status cork_buffer_write_fmt(cork_buffer *buf, const char *fmt, ...) {
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return CORK_ERR_INVALID;
    return cork_buffer_write_bytes(buf, tmp, (uint32_t)(n < (int)sizeof(tmp) ? n : (int)sizeof(tmp) - 1));
}

cork_status cork_buffer_write_repeated(cork_buffer *buf, uint8_t byte, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        cork_status status = cork_buffer_write_byte(buf, byte);
        if (status != CORK_OK) return status;
    }
    return CORK_OK;
}

void cork_buffer_trim(cork_buffer *buf, uint32_t new_size) {
    if (new_size < buf->offset) buf->offset = new_size;
}

cork_status cork_buffer_fill(cork_buffer *buf, uint8_t byte, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        cork_buffer_write_byte(buf, byte);
    }
    return CORK_OK;
}

cork_status cork_buffer_append_buffer(cork_buffer *buf, const cork_buffer *other) {
    return cork_buffer_write_bytes(buf, other->data, other->offset);
}

cork_status cork_buffer_prepend(cork_buffer *buf, const void *data, uint32_t len) {
    if (buf->offset + len > buf->capacity) {
        uint32_t new_cap = buf->capacity;
        while (new_cap < buf->offset + len) new_cap = new_cap ? new_cap * 2 : 64;
        uint8_t *new_data = (uint8_t *)realloc(buf->data, new_cap);
        if (!new_data) return CORK_ERR_NOMEM;
        buf->data = new_data;
        buf->capacity = new_cap;
    }
    memmove(buf->data + len, buf->data, buf->offset);
    memcpy(buf->data, data, len);
    buf->offset += len;
    return CORK_OK;
}

cork_status cork_buffer_insert(cork_buffer *buf, uint32_t pos, const void *data, uint32_t len) {
    if (pos > buf->offset) return CORK_ERR_BOUNDS;
    if (buf->offset + len > buf->capacity) {
        uint32_t new_cap = buf->capacity;
        while (new_cap < buf->offset + len) new_cap = new_cap ? new_cap * 2 : 64;
        uint8_t *new_data = (uint8_t *)realloc(buf->data, new_cap);
        if (!new_data) return CORK_ERR_NOMEM;
        buf->data = new_data;
        buf->capacity = new_cap;
    }
    memmove(buf->data + pos + len, buf->data + pos, buf->offset - pos);
    memcpy(buf->data + pos, data, len);
    buf->offset += len;
    return CORK_OK;
}

cork_status cork_buffer_erase(cork_buffer *buf, uint32_t pos, uint32_t len) {
    if (pos + len > buf->offset) return CORK_ERR_BOUNDS;
    memmove(buf->data + pos, buf->data + pos + len, buf->offset - pos - len);
    buf->offset -= len;
    return CORK_OK;
}

void cork_buffer_pop(cork_buffer *buf, uint32_t len) {
    if (len > buf->offset) len = buf->offset;
    buf->offset -= len;
}

uint8_t cork_buffer_last(const cork_buffer *buf) {
    if (buf->offset == 0) return 0;
    return buf->data[buf->offset - 1];
}

uint8_t cork_buffer_first(const cork_buffer *buf) {
    if (buf->offset == 0) return 0;
    return buf->data[0];
}

void cork_buffer_reverse(cork_buffer *buf) {
    for (uint32_t i = 0; i < buf->offset / 2; i++) {
        uint8_t tmp = buf->data[i];
        buf->data[i] = buf->data[buf->offset - 1 - i];
        buf->data[buf->offset - 1 - i] = tmp;
    }
}

cork_status cork_buffer_write_varint_raw(cork_buffer *buf, uint64_t value) {
    return cork_buffer_write_varint(buf, value);
}

bool cork_buffer_starts_with(const cork_buffer *buf, const void *prefix, uint32_t len) {
    if (buf->offset < len) return false;
    return memcmp(buf->data, prefix, len) == 0;
}

bool cork_buffer_ends_with(const cork_buffer *buf, const void *suffix, uint32_t len) {
    if (buf->offset < len) return false;
    return memcmp(buf->data + buf->offset - len, suffix, len) == 0;
}

cork_status cork_buffer_write_uint16_be(cork_buffer *buf, uint16_t val) {
    uint8_t bytes[2] = {(uint8_t)(val >> 8), (uint8_t)(val & 0xFF)};
    return cork_buffer_write_bytes(buf, bytes, 2);
}

cork_status cork_buffer_write_uint32_be(cork_buffer *buf, uint32_t val) {
    uint8_t bytes[4] = {(uint8_t)(val >> 24), (uint8_t)(val >> 16), (uint8_t)(val >> 8), (uint8_t)(val & 0xFF)};
    return cork_buffer_write_bytes(buf, bytes, 4);
}

cork_status cork_buffer_write_uint64_be(cork_buffer *buf, uint64_t val) {
    uint8_t bytes[8];
    for (int i = 7; i >= 0; i--) { bytes[i] = (uint8_t)(val & 0xFF); val >>= 8; }
    return cork_buffer_write_bytes(buf, bytes, 8);
}

cork_status cork_buffer_write_int8(cork_buffer *buf, int8_t val) {
    return cork_buffer_write_byte(buf, (uint8_t)val);
}

cork_status cork_buffer_write_int16(cork_buffer *buf, int16_t val) {
    uint8_t bytes[2] = {(uint8_t)(val & 0xFF), (uint8_t)((val >> 8) & 0xFF)};
    return cork_buffer_write_bytes(buf, bytes, 2);
}

cork_status cork_buffer_write_int32(cork_buffer *buf, int32_t val) {
    uint8_t bytes[4];
    for (int i = 0; i < 4; i++) { bytes[i] = (uint8_t)(val & 0xFF); val >>= 8; }
    return cork_buffer_write_bytes(buf, bytes, 4);
}

cork_status cork_buffer_write_int64(cork_buffer *buf, int64_t val) {
    uint8_t bytes[8];
    for (int i = 0; i < 8; i++) { bytes[i] = (uint8_t)(val & 0xFF); val >>= 8; }
    return cork_buffer_write_bytes(buf, bytes, 8);
}

cork_status cork_buffer_printf(cork_buffer *buf, const char *fmt, ...) {
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return CORK_ERR_INVALID;
    return cork_buffer_write_bytes(buf, tmp, (uint32_t)(n < 512 ? n : 511));
}

cork_status cork_buffer_write_uint64_be(cork_buffer *buf, uint64_t val) {
    uint8_t bytes[8];
    for (int i = 7; i >= 0; i--) { bytes[i] = (uint8_t)(val & 0xFF); val >>= 8; }
    return cork_buffer_write_bytes(buf, bytes, 8);
}

cork_status cork_buffer_printf(cork_buffer *buf, const char *fmt, ...) {
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) return CORK_ERR_INVALID;
    return cork_buffer_write_bytes(buf, tmp, (uint32_t)(n < 512 ? n : 511));
}
