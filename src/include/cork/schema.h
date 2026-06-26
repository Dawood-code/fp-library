#ifndef CORK_SCHEMA_H
#define CORK_SCHEMA_H

#include "cork/types.h"
#include "cork/buffer.h"
#include "cork/reader.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_message cork_message;
struct cork_field_value;
typedef struct cork_field_value cork_field_value;

typedef struct cork_field_def {
    uint32_t field_number;
    uint32_t field_type;
    uint32_t max_length;
    uint32_t flags;
} cork_field_def;

typedef struct cork_schema {
    cork_field_def *fields;
    uint32_t field_count;
    uint32_t field_capacity;
    uint32_t xor_key;
    uint32_t version;
} cork_schema;

cork_status cork_schema_init(cork_schema *schema);
void cork_schema_destroy(cork_schema *schema);
cork_status cork_schema_add_field(cork_schema *schema, uint32_t field_number, uint32_t field_type, uint32_t max_length);
const cork_field_def *cork_schema_lookup(const cork_schema *schema, uint32_t field_number);
cork_status cork_schema_merge(cork_schema *schema, const cork_schema *other);

cork_status cork_schema_remove_field(cork_schema *schema, uint32_t field_number);
void cork_schema_clear(cork_schema *schema);
uint32_t cork_schema_count(const cork_schema *schema);
cork_status cork_schema_validate_field(const cork_schema *schema, uint32_t field_number, uint32_t field_type, uint32_t length);
cork_status cork_schema_serialize(const cork_schema *schema, cork_buffer *buf);
cork_status cork_schema_deserialize(cork_schema *schema, cork_reader *rd);
const cork_field_def *cork_schema_lookup_by_type(const cork_schema *schema, uint32_t field_type);
const cork_field_def *cork_schema_get(const cork_schema *schema, uint32_t index);
bool cork_schema_has_field(const cork_schema *schema, uint32_t field_number);
cork_status cork_schema_set_xor_key(cork_schema *schema, uint32_t key);
cork_status cork_schema_clone(const cork_schema *src, cork_schema *dst);
bool cork_schema_is_compatible(const cork_schema *a, const cork_schema *b);
int cork_schema_diff(const cork_schema *a, const cork_schema *b, cork_buffer *out);
cork_status cork_schema_find_supertype(const cork_schema *a, const cork_schema *b, cork_schema *common);
cork_status cork_schema_validate_message_full(const cork_schema *schema, const cork_message *msg);
cork_status cork_schema_copy_field_names(const cork_schema *schema, char **names, uint32_t *count);
cork_status cork_schema_set_version(cork_schema *schema, uint32_t version);
cork_status cork_schema_find_field(const cork_schema *schema, cork_field_def *def, uint32_t max_count, uint32_t *count);
bool cork_schema_has_field_of_type(const cork_schema *schema, uint32_t field_type);
cork_status cork_schema_add_fields(cork_schema *schema, const cork_field_def *defs, uint32_t count);
cork_status cork_schema_validate_field_value(const cork_schema *schema, const cork_field_value *fv);

#ifdef __cplusplus
}
#endif

#endif



/* end of schema.h */
