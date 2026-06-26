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

#ifdef __cplusplus
}
#endif

#endif
