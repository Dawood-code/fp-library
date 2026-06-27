#include "fp_serialize.h"
#include "fp.h"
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

fp_error_t fp_serialize_varint_encode(fp_serialize_state_t* state, uint64_t value)
{
    if (!state)
        return FP_ERR_INVALID_PARAM;

    do {
        if (state->offset >= state->capacity) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        uint8_t byte = (uint8_t)(value & 0x7F);
        value >>= 7;
        if (value > 0)
            byte |= 0x80;

        state->data[state->offset++] = byte;
        if (state->offset > state->length)
            state->length = state->offset;
    } while (value > 0);

    return FP_OK;
}

fp_error_t fp_serialize_varint_decode(fp_deserialize_state_t* state, uint64_t* value_out)
{
    if (!state || !value_out)
        return FP_ERR_INVALID_PARAM;

    uint64_t result = 0;
    uint32_t shift = 0;
    uint32_t bytes_read = 0;

    while (bytes_read < 10) {
        if (state->offset >= state->length) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }

        uint8_t byte = state->data[state->offset++];
        result |= ((uint64_t)(byte & 0x7F)) << shift;
        shift += 7;
        bytes_read++;

        if (!(byte & 0x80)) {
            *value_out = result;
            return FP_OK;
        }
    }

    state->last_error = FP_ERR_BAD_LENGTH;
    return FP_ERR_BAD_LENGTH;
}

fp_error_t fp_serialize_pack_fields(fp_serialize_state_t* state,
                                     const uint8_t* values, const uint8_t* widths,
                                     uint32_t count)
{
    if (!state || !values || !widths || count == 0)
        return FP_ERR_INVALID_PARAM;

    uint64_t accum = 0;
    uint32_t bits_used = 0;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t width = (uint32_t)widths[i];
        uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1);
        accum |= ((uint64_t)values[i] & mask) << bits_used;
        bits_used += width;

        while (bits_used >= 8) {
            if (state->offset >= state->capacity) {
                state->last_error = FP_ERR_BUF_TOO_SMALL;
                return FP_ERR_BUF_TOO_SMALL;
            }
            state->data[state->offset++] = (uint8_t)(accum & 0xFF);
            if (state->offset > state->length)
                state->length = state->offset;
            accum >>= 8;
            bits_used -= 8;
        }
    }

    if (bits_used > 0) {
        if (state->offset >= state->capacity) {
            state->last_error = FP_ERR_BUF_TOO_SMALL;
            return FP_ERR_BUF_TOO_SMALL;
        }
        state->data[state->offset++] = (uint8_t)(accum & 0xFF);
        if (state->offset > state->length)
            state->length = state->offset;
    }

    return FP_OK;
}

fp_error_t fp_serialize_unpack_fields(fp_deserialize_state_t* state,
                                       uint8_t* values, const uint8_t* widths,
                                       uint32_t count)
{
    if (!state || !values || !widths || count == 0)
        return FP_ERR_INVALID_PARAM;

    uint64_t accum = 0;
    uint32_t bits_available = 0;

    for (uint32_t i = 0; i < count; i++) {
        uint32_t width = (uint32_t)widths[i];
        uint64_t mask = (width >= 64) ? ~0ULL : ((1ULL << width) - 1);

        while (bits_available < width) {
            if (state->offset >= state->length) {
                state->last_error = FP_ERR_BUF_TOO_SMALL;
                return FP_ERR_BUF_TOO_SMALL;
            }
            accum |= ((uint64_t)state->data[state->offset++]) << bits_available;
            bits_available += 8;
        }

        values[i] = (uint8_t)(accum & mask);
        accum >>= width;
        bits_available -= width;
    }

    return FP_OK;
}

uint32_t fp_serialize_varint_encoded_size(uint64_t value)
{
    uint32_t size = 0;
    do {
        size++;
        value >>= 7;
    } while (value > 0);
    return size;
}

bool fp_serialize_layout_has_field(const fp_struct_layout_t* layout, const char* name)
{
    if (!layout || !name)
        return false;

    for (uint32_t i = 0; i < layout->field_count; i++) {
        if (layout->fields[i].name &&
            strcmp(layout->fields[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

fp_error_t fp_serialize_layout_version(fp_struct_layout_t* layout, uint32_t version)
{
    if (!layout)
        return FP_ERR_INVALID_PARAM;
    layout->version = version;
    return FP_OK;
}

void fp_serialize_state_rewind(fp_serialize_state_t* state)
{
    if (!state)
        return;
    state->offset = 0;
    state->length = 0;
    state->last_error = FP_OK;
}

void fp_deserialize_state_rewind(fp_deserialize_state_t* state)
{
    if (!state)
        return;
    state->offset = 0;
    state->last_error = FP_OK;
    state->error_offset = 0;
}

bool fp_deserialize_state_has_more(const fp_deserialize_state_t* state)
{
    return state && state->offset < state->length;
}

uint32_t fp_serialize_state_remaining_capacity(const fp_serialize_state_t* state)
{
    if (!state || state->offset >= state->capacity)
        return 0;
    return state->capacity - state->offset;
}

fp_error_t fp_serialize_enum(fp_serialize_state_t* state, uint32_t value, uint32_t max_value)
{
    if (!state) return FP_ERR_INVALID_PARAM;
    if (value > max_value) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 > state->capacity) return FP_ERR_BUF_TOO_SMALL;
    state->data[state->offset++] = (uint8_t)(value & 0xFF);
    state->data[state->offset++] = (uint8_t)((value >> 8) & 0xFF);
    state->data[state->offset++] = (uint8_t)((value >> 16) & 0xFF);
    state->data[state->offset++] = (uint8_t)((value >> 24) & 0xFF);
    return FP_OK;
}

fp_error_t fp_serialize_string(fp_serialize_state_t* state, const char* str, uint32_t max_len)
{
    if (!state || !str) return FP_ERR_INVALID_PARAM;
    uint32_t len = (uint32_t)strnlen(str, max_len);
    if (state->offset + 2 + len > state->capacity) return FP_ERR_BUF_TOO_SMALL;
    state->data[state->offset++] = (uint8_t)(len & 0xFF);
    state->data[state->offset++] = (uint8_t)((len >> 8) & 0xFF);
    memcpy(state->data + state->offset, str, len);
    state->offset += len;
    return FP_OK;
}

fp_error_t fp_serialize_bytes(fp_serialize_state_t* state, const uint8_t* data, uint32_t length)
{
    if (!state || !data) return FP_ERR_INVALID_PARAM;
    if (state->offset + length > state->capacity) return FP_ERR_BUF_TOO_SMALL;
    memcpy(state->data + state->offset, data, length);
    state->offset += length;
    return FP_OK;
}

fp_error_t fp_deserialize_enum(fp_deserialize_state_t* state, uint32_t* value, uint32_t max_value)
{
    if (!state || !value) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 > state->length) return FP_ERR_BUF_TOO_SMALL;
    *value = (uint32_t)state->data[state->offset] |
             ((uint32_t)state->data[state->offset + 1] << 8) |
             ((uint32_t)state->data[state->offset + 2] << 16) |
             ((uint32_t)state->data[state->offset + 3] << 24);
    state->offset += 4;
    if (*value > max_value) return FP_ERR_INVALID_PARAM;
    return FP_OK;
}

fp_error_t fp_deserialize_string(fp_deserialize_state_t* state, char* buf, uint32_t* buf_len, uint32_t max_len)
{
    if (!state || !buf || !buf_len) return FP_ERR_INVALID_PARAM;
    if (state->offset + 2 > state->length) return FP_ERR_BUF_TOO_SMALL;
    uint32_t len = (uint32_t)state->data[state->offset] |
                   ((uint32_t)state->data[state->offset + 1] << 8);
    state->offset += 2;
    if (len > max_len) return FP_ERR_BUF_TOO_SMALL;
    if (state->offset + len > state->length) return FP_ERR_BUF_TOO_SMALL;
    memcpy(buf, state->data + state->offset, len);
    buf[len] = '\0';
    state->offset += len;
    *buf_len = len;
    return FP_OK;
}

fp_error_t fp_serialize_struct_begin(fp_serialize_state_t* state, uint16_t struct_id)
{
    if (!state) return FP_ERR_INVALID_PARAM;
    if (state->offset + 2 > state->capacity) return FP_ERR_BUF_TOO_SMALL;
    state->data[state->offset++] = (uint8_t)(struct_id & 0xFF);
    state->data[state->offset++] = (uint8_t)((struct_id >> 8) & 0xFF);
    return FP_OK;
}

fp_error_t fp_serialize_struct_end(fp_serialize_state_t* state)
{
    (void)state;
    return FP_OK;
}

fp_error_t fp_deserialize_struct_begin(fp_deserialize_state_t* state, uint16_t expected_id)
{
    if (!state) return FP_ERR_INVALID_PARAM;
    if (state->offset + 2 > state->length) return FP_ERR_BUF_TOO_SMALL;
    uint16_t id = (uint16_t)state->data[state->offset] |
                  ((uint16_t)state->data[state->offset + 1] << 8);
    state->offset += 2;
    if (id != expected_id) return FP_ERR_INVALID_PARAM;
    return FP_OK;
}

fp_error_t fp_deserialize_struct_end(fp_deserialize_state_t* state)
{
    (void)state;
    return FP_OK;
}

fp_error_t fp_serialize_array_u32(fp_serialize_state_t* state, const uint32_t* values, uint32_t count)
{
    if (!state || !values) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 + count * 4 > state->capacity) return FP_ERR_BUF_TOO_SMALL;
    state->data[state->offset++] = (uint8_t)(count & 0xFF);
    state->data[state->offset++] = (uint8_t)((count >> 8) & 0xFF);
    state->data[state->offset++] = (uint8_t)((count >> 16) & 0xFF);
    state->data[state->offset++] = (uint8_t)((count >> 24) & 0xFF);
    for (uint32_t i = 0; i < count; i++) {
        state->data[state->offset++] = (uint8_t)(values[i] & 0xFF);
        state->data[state->offset++] = (uint8_t)((values[i] >> 8) & 0xFF);
        state->data[state->offset++] = (uint8_t)((values[i] >> 16) & 0xFF);
        state->data[state->offset++] = (uint8_t)((values[i] >> 24) & 0xFF);
    }
    return FP_OK;
}

fp_error_t fp_deserialize_array_u32(fp_deserialize_state_t* state, uint32_t* values, uint32_t* count, uint32_t max_count)
{
    if (!state || !values || !count) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 > state->length) return FP_ERR_BUF_TOO_SMALL;
    uint32_t cnt = (uint32_t)state->data[state->offset] |
                   ((uint32_t)state->data[state->offset + 1] << 8) |
                   ((uint32_t)state->data[state->offset + 2] << 16) |
                   ((uint32_t)state->data[state->offset + 3] << 24);
    state->offset += 4;
    if (cnt > max_count) return FP_ERR_BUF_TOO_SMALL;
    if (state->offset + cnt * 4 > state->length) return FP_ERR_BUF_TOO_SMALL;
    for (uint32_t i = 0; i < cnt; i++) {
        values[i] = (uint32_t)state->data[state->offset] |
                    ((uint32_t)state->data[state->offset + 1] << 8) |
                    ((uint32_t)state->data[state->offset + 2] << 16) |
                    ((uint32_t)state->data[state->offset + 3] << 24);
        state->offset += 4;
    }
    *count = cnt;
    return FP_OK;
}

fp_error_t fp_serialize_version(fp_serialize_state_t* state, uint16_t major, uint16_t minor)
{
    if (!state) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 > state->capacity) return FP_ERR_BUF_TOO_SMALL;
    state->data[state->offset++] = (uint8_t)(major & 0xFF);
    state->data[state->offset++] = (uint8_t)((major >> 8) & 0xFF);
    state->data[state->offset++] = (uint8_t)(minor & 0xFF);
    state->data[state->offset++] = (uint8_t)((minor >> 8) & 0xFF);
    return FP_OK;
}

fp_error_t fp_deserialize_version(fp_deserialize_state_t* state, uint16_t* major, uint16_t* minor)
{
    if (!state || !major || !minor) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 > state->length) return FP_ERR_BUF_TOO_SMALL;
    *major = (uint16_t)state->data[state->offset] |
             ((uint16_t)state->data[state->offset + 1] << 8);
    *minor = (uint16_t)state->data[state->offset + 2] |
             ((uint16_t)state->data[state->offset + 3] << 8);
    state->offset += 4;
    return FP_OK;
}

fp_error_t fp_serialize_flags(fp_serialize_state_t* state, uint32_t flags)
{
    if (!state) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 > state->capacity) return FP_ERR_BUF_TOO_SMALL;
    state->data[state->offset++] = (uint8_t)(flags & 0xFF);
    state->data[state->offset++] = (uint8_t)((flags >> 8) & 0xFF);
    state->data[state->offset++] = (uint8_t)((flags >> 16) & 0xFF);
    state->data[state->offset++] = (uint8_t)((flags >> 24) & 0xFF);
    return FP_OK;
}

fp_error_t fp_deserialize_flags(fp_deserialize_state_t* state, uint32_t* flags)
{
    if (!state || !flags) return FP_ERR_INVALID_PARAM;
    if (state->offset + 4 > state->length) return FP_ERR_BUF_TOO_SMALL;
    *flags = (uint32_t)state->data[state->offset] |
             ((uint32_t)state->data[state->offset + 1] << 8) |
             ((uint32_t)state->data[state->offset + 2] << 16) |
             ((uint32_t)state->data[state->offset + 3] << 24);
    state->offset += 4;
    return FP_OK;
}
