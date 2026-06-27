#include "fp_buffer.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

fp_error_t fp_buffer_init(fp_buffer_t* buf, uint32_t initial_capacity)
{
    if (!buf || initial_capacity == 0)
        return FP_ERR_INVALID_PARAM;

    buf->data = (uint8_t*)malloc(initial_capacity);
    if (!buf->data)
        return FP_ERR_OUT_OF_MEMORY;

    buf->length = 0;
    buf->capacity = initial_capacity;
    buf->offset = 0;
    return FP_OK;
}

fp_error_t fp_buffer_resize(fp_buffer_t* buf, uint32_t new_capacity)
{
    if (!buf)
        return FP_ERR_INVALID_PARAM;

    if (new_capacity == buf->capacity)
        return FP_OK;

    uint8_t* new_data = (uint8_t*)realloc(buf->data, new_capacity);
    if (!new_data && new_capacity > 0)
        return FP_ERR_OUT_OF_MEMORY;

    if (new_capacity < buf->length)
        buf->length = new_capacity;

    if (buf->offset > buf->length)
        buf->offset = buf->length;

    buf->data = new_data;
    buf->capacity = new_capacity;
    return FP_OK;
}

void fp_buffer_free(fp_buffer_t* buf)
{
    if (!buf)
        return;
    free(buf->data);
    buf->data = NULL;
    buf->length = 0;
    buf->capacity = 0;
    buf->offset = 0;
}

fp_error_t fp_buffer_write(fp_buffer_t* buf, const uint8_t* data, uint32_t length)
{
    if (!buf || !data)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = buf->length + length;
    if (needed > buf->capacity) {
        uint32_t new_cap = buf->capacity * 2;
        while (new_cap < needed)
            new_cap *= 2;
        fp_error_t err = fp_buffer_resize(buf, new_cap);
        if (err != FP_OK)
            return err;
    }

    memcpy(buf->data + buf->length, data, length);
    buf->length += length;
    return FP_OK;
}

fp_error_t fp_buffer_read(fp_buffer_t* buf, uint8_t* out, uint32_t length)
{
    if (!buf || !out)
        return FP_ERR_INVALID_PARAM;

    if (buf->offset + length > buf->length)
        return FP_ERR_BUF_TOO_SMALL;

    memcpy(out, buf->data + buf->offset, length);
    buf->offset += length;
    return FP_OK;
}

uint32_t fp_buffer_remaining(const fp_buffer_t* buf)
{
    if (!buf)
        return 0;
    if (buf->offset >= buf->length)
        return 0;
    return buf->length - buf->offset;
}

void fp_buffer_reset(fp_buffer_t* buf)
{
    if (!buf)
        return;
    buf->length = 0;
    buf->offset = 0;
}

fp_error_t fp_buffer_ensure_capacity(fp_buffer_t* buf, uint32_t needed)
{
    if (!buf)
        return FP_ERR_INVALID_PARAM;

    if (needed <= buf->capacity)
        return FP_OK;

    uint32_t new_cap = buf->capacity;
    while (new_cap < needed)
        new_cap *= 2;

    uint8_t* new_data = (uint8_t*)realloc(buf->data, new_cap);
    if (!new_data)
        return FP_ERR_OUT_OF_MEMORY;

    buf->data = new_data;
    buf->capacity = new_cap;
    return FP_OK;
}

fp_error_t fp_buffer_copy(fp_buffer_t* dest, const fp_buffer_t* src)
{
    if (!dest || !src)
        return FP_ERR_INVALID_PARAM;

    fp_error_t err = fp_buffer_init(dest, src->capacity);
    if (err != FP_OK)
        return err;

    if (src->length > 0) {
        memcpy(dest->data, src->data, src->length);
        dest->length = src->length;
    }

    dest->offset = 0;
    return FP_OK;
}

fp_error_t fp_buffer_append(fp_buffer_t* dest, const fp_buffer_t* src)
{
    if (!dest || !src)
        return FP_ERR_INVALID_PARAM;

    return fp_buffer_write(dest, src->data + src->offset,
                           fp_buffer_remaining(src));
}

fp_error_t fp_buffer_advance(fp_buffer_t* buf, uint32_t count)
{
    if (!buf)
        return FP_ERR_INVALID_PARAM;

    if (buf->offset + count > buf->length)
        return FP_ERR_BUF_TOO_SMALL;

    buf->offset += count;
    return FP_OK;
}

fp_error_t fp_buffer_peek(const fp_buffer_t* buf, uint8_t* out, uint32_t length)
{
    if (!buf || !out)
        return FP_ERR_INVALID_PARAM;

    if (buf->offset + length > buf->length)
        return FP_ERR_BUF_TOO_SMALL;

    memcpy(out, buf->data + buf->offset, length);
    return FP_OK;
}

fp_error_t fp_buffer_fill(fp_buffer_t* buf, uint8_t byte, uint32_t count)
{
    if (!buf)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = buf->length + count;
    if (needed > buf->capacity) {
        fp_error_t err = fp_buffer_resize(buf, needed);
        if (err != FP_OK)
            return err;
    }

    memset(buf->data + buf->length, byte, count);
    buf->length += count;
    return FP_OK;
}

void fp_buffer_compact(fp_buffer_t* buf)
{
    if (!buf || buf->offset == 0)
        return;

    uint32_t remaining = fp_buffer_remaining(buf);
    if (remaining > 0 && buf->offset > 0) {
        memmove(buf->data, buf->data + buf->offset, remaining);
    }
    buf->length = remaining;
    buf->offset = 0;
}

uint32_t fp_buffer_capacity(const fp_buffer_t* buf)
{
    return buf ? buf->capacity : 0;
}

bool fp_buffer_empty(const fp_buffer_t* buf)
{
    return !buf || buf->length == 0;
}

uint8_t* fp_buffer_data_at(const fp_buffer_t* buf, uint32_t offset)
{
    if (!buf || offset >= buf->length)
        return NULL;
    return buf->data + offset;
}

bool fp_buffer_has_data(const fp_buffer_t* buf)
{
    return buf && buf->length > 0 && buf->offset < buf->length;
}

uint32_t fp_buffer_offset(const fp_buffer_t* buf)
{
    return buf ? buf->offset : 0;
}
