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
