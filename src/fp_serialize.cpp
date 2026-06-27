#include "fp_serialize.h"
#include "fp_crypto.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

fp_error_t fp_serialize_layout_init(fp_struct_layout_t* layout,
                                     const fp_field_descriptor_t* fields,
                                     uint32_t field_count)
{
    if (!layout || !fields || field_count == 0)
        return FP_ERR_INVALID_PARAM;

    layout->fields = fields;
    layout->field_count = field_count;
    layout->version = 1;

    uint32_t total = 0;
    for (uint32_t i = 0; i < field_count; i++) {
        if (fields[i].type == FP_FIELD_BYTES || fields[i].type == FP_FIELD_STRING) {
            total += 4;
        }
        total += fp_serialize_field_size(&fields[i]) * (fields[i].count > 0 ? fields[i].count : 1);
    }

    layout->total_size = total;
    return FP_OK;
}

bool fp_serialize_field_is_valid(const fp_field_descriptor_t* field)
{
    if (!field)
        return false;

    switch (field->type) {
    case FP_FIELD_UINT8:
    case FP_FIELD_UINT16:
    case FP_FIELD_UINT32:
    case FP_FIELD_UINT64:
    case FP_FIELD_INT8:
    case FP_FIELD_INT16:
    case FP_FIELD_INT32:
    case FP_FIELD_INT64:
    case FP_FIELD_BYTES:
    case FP_FIELD_STRING:
    case FP_FIELD_STRUCT:
    case FP_FIELD_ARRAY_U8:
    case FP_FIELD_ARRAY_U16:
    case FP_FIELD_ARRAY_U32:
    case FP_FIELD_FLAGS:
        return true;
    default:
        return false;
    }
}

uint32_t fp_serialize_field_size(const fp_field_descriptor_t* field)
{
    if (!field)
        return 0;

    switch (field->type) {
    case FP_FIELD_UINT8:
    case FP_FIELD_INT8:
        return 1;
    case FP_FIELD_UINT16:
    case FP_FIELD_INT16:
        return 2;
    case FP_FIELD_UINT32:
    case FP_FIELD_INT32:
    case FP_FIELD_FLAGS:
        return 4;
    case FP_FIELD_UINT64:
    case FP_FIELD_INT64:
        return 8;
    case FP_FIELD_BYTES:
    case FP_FIELD_STRING:
        return 0;
    case FP_FIELD_ARRAY_U8:
        return 1;
    case FP_FIELD_ARRAY_U16:
        return 2;
    case FP_FIELD_ARRAY_U32:
        return 4;
    case FP_FIELD_STRUCT:
        return 0;
    default:
        return 0;
    }
}

void fp_deserialize_state_init(fp_deserialize_state_t* state,
                                const uint8_t* data, uint32_t length)
{
    if (!state)
        return;
    state->data = data;
    state->length = length;
    state->offset = 0;
    state->last_error = FP_OK;
    state->error_offset = 0;
}

void fp_serialize_state_init(fp_serialize_state_t* state,
                              uint8_t* buffer, uint32_t capacity)
{
    if (!state)
        return;
    state->data = buffer;
    state->length = 0;
    state->capacity = capacity;
    state->offset = 0;
    state->last_error = FP_OK;
}

static fp_error_t deserialize_basic(fp_deserialize_state_t* state,
                                     fp_field_type_t type, void* output)
{
    if (!state || !output)
        return FP_ERR_INVALID_PARAM;

    uint32_t size = 0;
    switch (type) {
    case FP_FIELD_UINT8:
    case FP_FIELD_INT8:
        size = 1;
        break;
    case FP_FIELD_UINT16:
    case FP_FIELD_INT16:
        size = 2;
        break;
    case FP_FIELD_UINT32:
    case FP_FIELD_INT32:
    case FP_FIELD_FLAGS:
        size = 4;
        break;
    case FP_FIELD_UINT64:
    case FP_FIELD_INT64:
        size = 8;
        break;
    default:
        return FP_ERR_UNSUPPORTED_TYPE;
    }

    if (state->offset + size > state->length) {
        state->last_error = FP_ERR_BUF_TOO_SMALL;
        state->error_offset = state->offset;
        return FP_ERR_BUF_TOO_SMALL;
    }

    memcpy(output, state->data + state->offset, size);
    state->offset += size;
    return FP_OK;
}

fp_error_t fp_deserialize_field(fp_deserialize_state_t* state,
                                 const fp_field_descriptor_t* field, void* output)
{
    if (!state || !field || !output)
        return FP_ERR_INVALID_PARAM;

    uint32_t count = field->count > 0 ? field->count : 1;

    switch (field->type) {
    case FP_FIELD_UINT8:
    case FP_FIELD_UINT16:
    case FP_FIELD_UINT32:
    case FP_FIELD_UINT64:
    case FP_FIELD_INT8:
    case FP_FIELD_INT16:
    case FP_FIELD_INT32:
    case FP_FIELD_INT64:
    case FP_FIELD_FLAGS: {
        for (uint32_t i = 0; i < count; i++) {
            fp_error_t err = deserialize_basic(state, field->type,
                                                (uint8_t*)output + i * fp_serialize_field_size(field));
            if (err != FP_OK)
                return err;
        }
        return FP_OK;
    }

    case FP_FIELD_BYTES: {
        if (state->offset + 4 > state->length) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        uint32_t byte_len = (uint32_t)state->data[state->offset] |
                             ((uint32_t)state->data[state->offset + 1] << 8) |
                             ((uint32_t)state->data[state->offset + 2] << 16) |
                             ((uint32_t)state->data[state->offset + 3] << 24);
        state->offset += 4;

        if (state->offset + byte_len > state->length) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        memcpy(output, state->data + state->offset, byte_len);
        state->offset += byte_len;
        return FP_OK;
    }

    case FP_FIELD_STRING: {
        if (state->offset + 4 > state->length) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        uint32_t str_len = (uint32_t)state->data[state->offset] |
                            ((uint32_t)state->data[state->offset + 1] << 8) |
                            ((uint32_t)state->data[state->offset + 2] << 16) |
                            ((uint32_t)state->data[state->offset + 3] << 24);
        state->offset += 4;

        if (state->offset + str_len > state->length) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        memcpy(output, state->data + state->offset, str_len);
        ((char*)output)[str_len] = '\0';
        state->offset += str_len;
        return FP_OK;
    }

    default:
        return FP_ERR_UNSUPPORTED_TYPE;
    }
}

fp_error_t fp_deserialize_struct(fp_deserialize_state_t* state,
                                  const fp_struct_layout_t* layout, void* output)
{
    if (!state || !layout || !output)
        return FP_ERR_INVALID_PARAM;

    uint8_t* out_bytes = (uint8_t*)output;

    for (uint32_t i = 0; i < layout->field_count; i++) {
        const fp_field_descriptor_t* field = &layout->fields[i];

        if (field->offset > 0) {
            fp_error_t err = fp_deserialize_field(state, field, out_bytes + field->offset);
            if (err != FP_OK) {
                fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Deserialize field '%s' failed: %d",
                                 field->name ? field->name : "?", err);
                state->last_error = err;
                return err;
            }
        } else {
            fp_error_t err = fp_deserialize_field(state, field, out_bytes);
            if (err != FP_OK) {
                return err;
            }
        }
    }

    return FP_OK;
}

static fp_error_t serialize_basic(fp_serialize_state_t* state,
                                   fp_field_type_t type, const void* input)
{
    if (!state || !input)
        return FP_ERR_INVALID_PARAM;

    uint32_t size = 0;
    switch (type) {
    case FP_FIELD_UINT8:
    case FP_FIELD_INT8:
        size = 1;
        break;
    case FP_FIELD_UINT16:
    case FP_FIELD_INT16:
        size = 2;
        break;
    case FP_FIELD_UINT32:
    case FP_FIELD_INT32:
    case FP_FIELD_FLAGS:
        size = 4;
        break;
    case FP_FIELD_UINT64:
    case FP_FIELD_INT64:
        size = 8;
        break;
    default:
        return FP_ERR_UNSUPPORTED_TYPE;
    }

    if (state->offset + size > state->capacity) {
        state->last_error = FP_ERR_BUF_TOO_SMALL;
        return FP_ERR_BUF_TOO_SMALL;
    }

    memcpy(state->data + state->offset, input, size);
    state->offset += size;
    if (state->offset > state->length)
        state->length = state->offset;
    return FP_OK;
}

fp_error_t fp_serialize_field(fp_serialize_state_t* state,
                               const fp_field_descriptor_t* field, const void* input)
{
    if (!state || !field || !input)
        return FP_ERR_INVALID_PARAM;

    uint32_t count = field->count > 0 ? field->count : 1;

    switch (field->type) {
    case FP_FIELD_UINT8:
    case FP_FIELD_UINT16:
    case FP_FIELD_UINT32:
    case FP_FIELD_UINT64:
    case FP_FIELD_INT8:
    case FP_FIELD_INT16:
    case FP_FIELD_INT32:
    case FP_FIELD_INT64:
    case FP_FIELD_FLAGS: {
        for (uint32_t i = 0; i < count; i++) {
            fp_error_t err = serialize_basic(state, field->type,
                                             (const uint8_t*)input + i * fp_serialize_field_size(field));
            if (err != FP_OK)
                return err;
        }
        return FP_OK;
    }

    case FP_FIELD_BYTES: {
        uint32_t byte_len = field->count > 0 ? field->count : 0;
        if (state->offset + 4 + byte_len > state->capacity) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        state->data[state->offset] = (uint8_t)(byte_len & 0xFF);
        state->data[state->offset + 1] = (uint8_t)((byte_len >> 8) & 0xFF);
        state->data[state->offset + 2] = (uint8_t)((byte_len >> 16) & 0xFF);
        state->data[state->offset + 3] = (uint8_t)((byte_len >> 24) & 0xFF);
        state->offset += 4;

        memcpy(state->data + state->offset, input, byte_len);
        state->offset += byte_len;

        if (state->offset > state->length)
            state->length = state->offset;
        return FP_OK;
    }

    case FP_FIELD_STRING: {
        uint32_t str_len = (uint32_t)strlen((const char*)input);
        if (state->offset + 4 + str_len > state->capacity) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        state->data[state->offset] = (uint8_t)(str_len & 0xFF);
        state->data[state->offset + 1] = (uint8_t)((str_len >> 8) & 0xFF);
        state->data[state->offset + 2] = (uint8_t)((str_len >> 16) & 0xFF);
        state->data[state->offset + 3] = (uint8_t)((str_len >> 24) & 0xFF);
        state->offset += 4;

        memcpy(state->data + state->offset, input, str_len);
        state->offset += str_len;

        if (state->offset > state->length)
            state->length = state->offset;
        return FP_OK;
    }

    default:
        return FP_ERR_UNSUPPORTED_TYPE;
    }
}

fp_error_t fp_serialize_struct(fp_serialize_state_t* state,
                                const fp_struct_layout_t* layout, const void* input)
{
    if (!state || !layout || !input)
        return FP_ERR_INVALID_PARAM;

    const uint8_t* in_bytes = (const uint8_t*)input;

    for (uint32_t i = 0; i < layout->field_count; i++) {
        const fp_field_descriptor_t* field = &layout->fields[i];

        if (field->offset > 0) {
            fp_error_t err = fp_serialize_field(state, field, in_bytes + field->offset);
            if (err != FP_OK) {
                return err;
            }
        } else {
            fp_error_t err = fp_serialize_field(state, field, in_bytes);
            if (err != FP_OK) {
                return err;
            }
        }
    }

    return FP_OK;
}

uint32_t fp_deserialize_remaining(const fp_deserialize_state_t* state)
{
    if (!state)
        return 0;
    if (state->offset >= state->length)
        return 0;
    return state->length - state->offset;
}

uint32_t fp_serialize_written(const fp_serialize_state_t* state)
{
    if (!state)
        return 0;
    return state->length;
}

bool fp_deserialize_validate_crc(const fp_deserialize_state_t* state)
{
    if (!state || state->length < 4)
        return false;

    uint32_t crc_pos = state->length - 4;
    uint32_t stored_crc = (uint32_t)state->data[crc_pos] |
                           ((uint32_t)state->data[crc_pos + 1] << 8) |
                           ((uint32_t)state->data[crc_pos + 2] << 16) |
                           ((uint32_t)state->data[crc_pos + 3] << 24);

    uint32_t computed = fp_crypto_crc32_compute(state->data, crc_pos);
    return computed == stored_crc;
}

void fp_serialize_append_crc(fp_serialize_state_t* state)
{
    if (!state || state->length + 4 > state->capacity)
        return;

    uint32_t crc = fp_crypto_crc32_compute(state->data, state->length);

    state->data[state->length] = (uint8_t)(crc & 0xFF);
    state->data[state->length + 1] = (uint8_t)((crc >> 8) & 0xFF);
    state->data[state->length + 2] = (uint8_t)((crc >> 16) & 0xFF);
    state->data[state->length + 3] = (uint8_t)((crc >> 24) & 0xFF);
    state->length += 4;
}
