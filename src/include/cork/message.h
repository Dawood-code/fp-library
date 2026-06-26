#ifndef CORK_MESSAGE_H
#define CORK_MESSAGE_H

#include "cork/types.h"
#include "cork/buffer.h"
#include "cork/reader.h"
#include "cork/schema.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_resource_ref {
    cork_resource_id res_id;
    cork_session_id sess_id;
    void *resolved_ptr;
    uint32_t ptr_size;
    uint32_t ref_count;
} cork_resource_ref;

typedef struct cork_field_value {
    uint32_t field_number;
    uint32_t field_type;
    uint32_t wire_type;
    uint32_t length;
    union {
        uint64_t varint_val;
        uint32_t fixed32_val;
        uint64_t fixed64_val;
        struct {
            const void *data;
            uint32_t data_len;
        } bytes;
        struct {
            cork_resource_ref *resource;
        } res;
    } value;
} cork_field_value;

typedef struct cork_message {
    cork_field_value *fields;
    uint32_t field_count;
    uint32_t field_capacity;
    cork_buffer *pool;
    uint32_t pool_offset;
    uint32_t ref_count;
    cork_session_id session_id;
} cork_message;

cork_status cork_message_init(cork_message *msg, cork_buffer *pool);
void cork_message_destroy(cork_message *msg);
cork_field_value *cork_message_add_field(cork_message *msg);
cork_status cork_message_decode(cork_message *msg, cork_reader *rd, const cork_schema *schema, uint32_t depth);
cork_status cork_message_clone(cork_message *dest, const cork_message *src, cork_buffer *pool);
cork_status cork_message_resolve_resources(cork_message *msg, void *session_context);
void cork_message_retain(cork_message *msg);
void cork_message_release(cork_message *msg);

cork_field_value *cork_message_find_field(const cork_message *msg, uint32_t field_number);
cork_field_value *cork_message_find_field_by_type(const cork_message *msg, uint32_t field_type);
cork_status cork_message_merge(cork_message *dest, const cork_message *src, uint32_t strategy);
cork_status cork_message_remove_field(cork_message *msg, uint32_t index);
cork_status cork_message_remove_field_by_number(cork_message *msg, uint32_t field_number);
cork_status cork_message_clear(cork_message *msg);
uint32_t cork_message_field_count(const cork_message *msg);
const cork_field_value *cork_message_get_field(const cork_message *msg, uint32_t index);
cork_status cork_message_set_int(cork_message *msg, uint32_t field_number, int64_t value);
cork_status cork_message_set_uint(cork_message *msg, uint32_t field_number, uint64_t value);
cork_status cork_message_set_string(cork_message *msg, uint32_t field_number, const char *str, uint32_t len);
cork_status cork_message_set_bytes(cork_message *msg, uint32_t field_number, const void *data, uint32_t len);
cork_status cork_message_set_bool(cork_message *msg, uint32_t field_number, bool value);
cork_status cork_message_set_float(cork_message *msg, uint32_t field_number, float value);
cork_status cork_message_set_double(cork_message *msg, uint32_t field_number, double value);
cork_status cork_message_set_resource(cork_message *msg, uint32_t field_number, cork_resource_id rid, cork_session_id sid);
bool cork_message_has_field(const cork_message *msg, uint32_t field_number);
cork_status cork_message_compare(const cork_message *a, const cork_message *b, int *result);
cork_status cork_message_checksum(const cork_message *msg, uint32_t *checksum);

#ifdef __cplusplus
}
#endif

#endif



/* end of message.h */


