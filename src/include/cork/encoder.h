#ifndef CORK_ENCODER_H
#define CORK_ENCODER_H

#include "cork/types.h"
#include "cork/buffer.h"
#include "cork/message.h"
#include "cork/reader.h"

#ifdef __cplusplus
extern "C" {
#endif

cork_status cork_encode_message(const cork_message *msg, cork_buffer *out);
cork_status cork_encode_field(cork_buffer *out, const cork_field_value *field);
cork_status cork_encode_frame(uint8_t payload_type, const void *payload, uint32_t payload_len, cork_buffer *out);
uint32_t cork_calculate_checksum(const void *data, uint32_t len);
bool cork_verify_checksum(const void *data, uint32_t len, uint32_t expected);

cork_status cork_encode_field_raw(cork_buffer *out, uint32_t field_number, uint32_t wire_type, const void *data, uint32_t len);
cork_status cork_encode_int32(cork_buffer *out, uint32_t field_number, int32_t value);
cork_status cork_encode_uint32(cork_buffer *out, uint32_t field_number, uint32_t value);
cork_status cork_encode_int64(cork_buffer *out, uint32_t field_number, int64_t value);
cork_status cork_encode_uint64(cork_buffer *out, uint32_t field_number, uint64_t value);
cork_status cork_encode_bool(cork_buffer *out, uint32_t field_number, bool value);
cork_status cork_encode_float(cork_buffer *out, uint32_t field_number, float value);
cork_status cork_encode_double(cork_buffer *out, uint32_t field_number, double value);
cork_status cork_encode_string(cork_buffer *out, uint32_t field_number, const char *str);
cork_status cork_encode_bytes(cork_buffer *out, uint32_t field_number, const void *data, uint32_t len);
cork_status cork_encode_message_field(cork_buffer *out, uint32_t field_number, const cork_message *msg);
uint32_t cork_sizeof_varint(uint64_t value);
uint32_t cork_sizeof_field(uint32_t field_number, uint32_t wire_type, uint32_t data_length);
cork_status cork_encode_message_header(cork_buffer *out, uint32_t message_size);
cork_status cork_encode_packed_varint(cork_buffer *out, uint32_t field_number, const uint64_t *values, uint32_t count);
cork_status cork_encode_packed_fixed32(cork_buffer *out, uint32_t field_number, const uint32_t *values, uint32_t count);
cork_status cork_encode_packed_fixed64(cork_buffer *out, uint32_t field_number, const uint64_t *values, uint32_t count);
cork_status cork_encode_message_array(cork_buffer *out, uint32_t field_number, const cork_message *msgs, uint32_t count);
cork_status cork_encode_varint_array(cork_buffer *out, uint32_t field_number, const uint64_t *values, uint32_t count);
uint32_t cork_encode_measure_varint(uint64_t value);
uint32_t cork_encode_measure_message(const cork_message *msg);
cork_status cork_encode_sint32(cork_buffer *out, uint32_t field_number, int32_t value);
cork_status cork_encode_sint64(cork_buffer *out, uint32_t field_number, int64_t value);
cork_status cork_encode_fixed32(cork_buffer *out, uint32_t field_number, uint32_t value);
cork_status cork_encode_fixed64(cork_buffer *out, uint32_t field_number, uint64_t value);
cork_status cork_encode_sfixed32(cork_buffer *out, uint32_t field_number, int32_t value);
cork_status cork_encode_sfixed64(cork_buffer *out, uint32_t field_number, int64_t value);
cork_status cork_encode_map_entry(cork_buffer *out, uint32_t field_number, const char *key, uint32_t key_len, const void *value, uint32_t value_len);
cork_status cork_encode_enum(cork_buffer *out, uint32_t field_number, uint32_t enum_value);
cork_status cork_encode_empty(cork_buffer *out, uint32_t field_number);

#ifdef __cplusplus
}
#endif

#endif



/* end of encoder.h */


