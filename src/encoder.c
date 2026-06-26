#include "cork/encoder.h"
#include <string.h>
#include <stdlib.h>

uint32_t cork_calculate_checksum(const void *data, uint32_t len) {
    uint32_t checksum = 0xFFFFFFFF;
    const uint8_t *bytes = (const uint8_t *)data;
    for (uint32_t i = 0; i < len; i++) {
        checksum ^= bytes[i];
        for (int j = 0; j < 8; j++) {
            if (checksum & 1) {
                checksum = (checksum >> 1) ^ 0xEDB88320;
            } else {
                checksum >>= 1;
            }
        }
    }
    return ~checksum;
}

bool cork_verify_checksum(const void *data, uint32_t len, uint32_t expected) {
    uint32_t actual = cork_calculate_checksum(data, len);
    return actual == expected;
}

cork_status cork_encode_message(const cork_message *msg, cork_buffer *out) {
    for (uint32_t i = 0; i < msg->field_count; i++) {
        cork_status status = cork_encode_field(out, &msg->fields[i]);
        if (status != CORK_OK) return status;
    }
    return CORK_OK;
}

cork_status cork_encode_field(cork_buffer *out, const cork_field_value *field) {
    uint64_t tag = ((uint64_t)field->field_number << 3) | field->wire_type;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;

    switch (field->wire_type) {
        case CORK_WIRE_VARINT:
            return cork_buffer_write_varint(out, field->value.varint_val);
        case CORK_WIRE_FIXED32:
            return cork_buffer_write_uint32(out, field->value.fixed32_val);
        case CORK_WIRE_FIXED64: {
            for (int i = 0; i < 8; i++) {
                cork_buffer_write_byte(out, (uint8_t)(field->value.fixed64_val >> (i * 8)));
            }
            return CORK_OK;
        }
        case CORK_WIRE_LENGTH: {
            status = cork_buffer_write_varint(out, field->value.bytes.data_len);
            if (status != CORK_OK) return status;
            if (field->value.bytes.data && field->value.bytes.data_len > 0) {
                return cork_buffer_write_bytes(out, field->value.bytes.data, field->value.bytes.data_len);
            }
            return CORK_OK;
        }
        default:
            return CORK_ERR_CORRUPT;
    }
}

cork_status cork_encode_frame(uint8_t payload_type, const void *payload, uint32_t payload_len, cork_buffer *out) {
    cork_status status = cork_buffer_write_uint32(out, CORK_MAGIC);
    if (status != CORK_OK) return status;
    cork_buffer_write_byte(out, CORK_VERSION);
    cork_buffer_write_byte(out, 0);
    cork_buffer_write_uint32(out, payload_len);
    cork_buffer_write_byte(out, payload_type);
    cork_buffer_write_bytes(out, payload, payload_len);

    uint32_t checksum = cork_calculate_checksum(payload, payload_len);
    return cork_buffer_write_uint32(out, checksum);
}

cork_status cork_encode_field_raw(cork_buffer *out, uint32_t field_number, uint32_t wire_type, const void *data, uint32_t len) {
    uint64_t tag = ((uint64_t)field_number << 3) | wire_type;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;
    if (wire_type == CORK_WIRE_LENGTH) {
        status = cork_buffer_write_varint(out, len);
        if (status != CORK_OK) return status;
    }
    return cork_buffer_write_bytes(out, data, len);
}

cork_status cork_encode_int32(cork_buffer *out, uint32_t field_number, int32_t value) {
    return cork_buffer_write_varint(out, ((uint64_t)(uint32_t)value));
}

cork_status cork_encode_uint32(cork_buffer *out, uint32_t field_number, uint32_t value) {
    (void)field_number;
    return cork_buffer_write_varint(out, value);
}

cork_status cork_encode_int64(cork_buffer *out, uint32_t field_number, int64_t value) {
    return cork_buffer_write_varint(out, (uint64_t)value);
}

cork_status cork_encode_uint64(cork_buffer *out, uint32_t field_number, uint64_t value) {
    uint64_t tag = ((uint64_t)field_number << 3) | CORK_WIRE_VARINT;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;
    return cork_buffer_write_varint(out, value);
}

cork_status cork_encode_bool(cork_buffer *out, uint32_t field_number, bool value) {
    uint64_t tag = ((uint64_t)field_number << 3) | CORK_WIRE_VARINT;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;
    return cork_buffer_write_varint(out, value ? 1 : 0);
}

cork_status cork_encode_float(cork_buffer *out, uint32_t field_number, float value) {
    uint64_t tag = ((uint64_t)field_number << 3) | CORK_WIRE_FIXED32;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;
    uint32_t tmp; memcpy(&tmp, &value, 4);
    return cork_buffer_write_uint32(out, tmp);
}

cork_status cork_encode_double(cork_buffer *out, uint32_t field_number, double value) {
    uint64_t tag = ((uint64_t)field_number << 3) | CORK_WIRE_FIXED64;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;
    uint64_t tmp; memcpy(&tmp, &value, 8);
    return cork_buffer_write_uint64(out, tmp);
}

cork_status cork_encode_string(cork_buffer *out, uint32_t field_number, const char *str) {
    uint32_t len = str ? (uint32_t)strlen(str) : 0;
    return cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, str, len);
}

cork_status cork_encode_bytes(cork_buffer *out, uint32_t field_number, const void *data, uint32_t len) {
    return cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, data, len);
}

cork_status cork_encode_message_field(cork_buffer *out, uint32_t field_number, const cork_message *msg) {
    cork_buffer tmp;
    cork_buffer_init(&tmp);
    cork_encode_message(msg, &tmp);
    cork_status status = cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, tmp.data, tmp.offset);
    cork_buffer_destroy(&tmp);
    return status;
}

uint32_t cork_sizeof_varint(uint64_t value) {
    uint32_t size = 0;
    do { size++; value >>= 7; } while (value);
    return size;
}

uint32_t cork_sizeof_field(uint32_t field_number, uint32_t wire_type, uint32_t data_length) {
    uint64_t tag = ((uint64_t)field_number << 3) | wire_type;
    uint32_t size = cork_sizeof_varint(tag);
    if (wire_type == CORK_WIRE_LENGTH) {
        size += cork_sizeof_varint(data_length);
        size += data_length;
    } else if (wire_type == CORK_WIRE_FIXED32) {
        size += 4;
    } else if (wire_type == CORK_WIRE_FIXED64) {
        size += 8;
    } else if (wire_type == CORK_WIRE_VARINT) {
        size += cork_sizeof_varint(data_length);
    }
    return size;
}

cork_status cork_encode_message_header(cork_buffer *out, uint32_t message_size) {
    return cork_buffer_write_varint(out, message_size);
}

cork_status cork_encode_packed_varint(cork_buffer *out, uint32_t field_number, const uint64_t *values, uint32_t count) {
    cork_buffer tmp;
    cork_buffer_init(&tmp);
    for (uint32_t i = 0; i < count; i++) {
        cork_buffer_write_varint(&tmp, values[i]);
    }
    cork_status status = cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, tmp.data, tmp.offset);
    cork_buffer_destroy(&tmp);
    return status;
}

cork_status cork_encode_packed_fixed32(cork_buffer *out, uint32_t field_number, const uint32_t *values, uint32_t count) {
    cork_buffer tmp;
    cork_buffer_init(&tmp);
    for (uint32_t i = 0; i < count; i++) cork_buffer_write_uint32(&tmp, values[i]);
    cork_status status = cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, tmp.data, tmp.offset);
    cork_buffer_destroy(&tmp);
    return status;
}

cork_status cork_encode_packed_fixed64(cork_buffer *out, uint32_t field_number, const uint64_t *values, uint32_t count) {
    cork_buffer tmp;
    cork_buffer_init(&tmp);
    for (uint32_t i = 0; i < count; i++) cork_buffer_write_uint64(&tmp, values[i]);
    cork_status status = cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, tmp.data, tmp.offset);
    cork_buffer_destroy(&tmp);
    return status;
}

cork_status cork_encode_message_array(cork_buffer *out, uint32_t field_number, const cork_message *msgs, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        cork_status status = cork_encode_message_field(out, field_number, &msgs[i]);
        if (status != CORK_OK) return status;
    }
    return CORK_OK;
}

cork_status cork_encode_varint_array(cork_buffer *out, uint32_t field_number, const uint64_t *values, uint32_t count) {
    uint64_t tag = ((uint64_t)field_number << 3) | CORK_WIRE_VARINT;
    for (uint32_t i = 0; i < count; i++) {
        cork_status status = cork_buffer_write_varint(out, tag);
        if (status != CORK_OK) return status;
        status = cork_buffer_write_varint(out, values[i]);
        if (status != CORK_OK) return status;
    }
    return CORK_OK;
}

uint32_t cork_encode_measure_varint(uint64_t value) {
    uint32_t n = 0;
    do { n++; value >>= 7; } while (value);
    return n;
}

uint32_t cork_encode_measure_message(const cork_message *msg) {
    cork_buffer tmp;
    cork_buffer_init(&tmp);
    cork_encode_message(msg, &tmp);
    uint32_t size = tmp.offset;
    cork_buffer_destroy(&tmp);
    return size;
}

cork_status cork_encode_sint32(cork_buffer *out, uint32_t field_number, int32_t value) {
    uint64_t encoded = ((uint64_t)value << 1) ^ ((uint64_t)value >> 31);
    return cork_encode_uint64(out, field_number, encoded);
}

cork_status cork_encode_sint64(cork_buffer *out, uint32_t field_number, int64_t value) {
    uint64_t encoded = ((uint64_t)value << 1) ^ ((uint64_t)value >> 63);
    return cork_encode_uint64(out, field_number, encoded);
}

cork_status cork_encode_fixed32(cork_buffer *out, uint32_t field_number, uint32_t value) {
    uint64_t tag = ((uint64_t)field_number << 3) | CORK_WIRE_FIXED32;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;
    return cork_buffer_write_uint32(out, value);
}

cork_status cork_encode_fixed64(cork_buffer *out, uint32_t field_number, uint64_t value) {
    uint64_t tag = ((uint64_t)field_number << 3) | CORK_WIRE_FIXED64;
    cork_status status = cork_buffer_write_varint(out, tag);
    if (status != CORK_OK) return status;
    return cork_buffer_write_uint64(out, value);
}

cork_status cork_encode_sfixed32(cork_buffer *out, uint32_t field_number, int32_t value) {
    uint32_t tmp;
    memcpy(&tmp, &value, 4);
    return cork_encode_fixed32(out, field_number, tmp);
}

cork_status cork_encode_sfixed64(cork_buffer *out, uint32_t field_number, int64_t value) {
    uint64_t tmp;
    memcpy(&tmp, &value, 8);
    return cork_encode_fixed64(out, field_number, tmp);
}

cork_status cork_encode_map_entry(cork_buffer *out, uint32_t field_number, const char *key, uint32_t key_len, const void *value, uint32_t value_len) {
    cork_buffer entry;
    cork_buffer_init(&entry);
    cork_encode_string(&entry, 1, key);
    cork_encode_bytes(&entry, 2, value, value_len);
    cork_status status = cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, entry.data, entry.offset);
    cork_buffer_destroy(&entry);
    return status;
}

cork_status cork_encode_enum(cork_buffer *out, uint32_t field_number, uint32_t enum_value) {
    return cork_encode_uint64(out, field_number, enum_value);
}

cork_status cork_encode_empty(cork_buffer *out, uint32_t field_number) {
    cork_status status = cork_encode_field_raw(out, field_number, CORK_WIRE_LENGTH, "", 0);
    return status;
}



/* end of encoder.c */
