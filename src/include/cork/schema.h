#ifndef CORK_SCHEMA_H
#define CORK_SCHEMA_H

#include "cork/types.h"

#ifdef __cplusplus
extern "C" {
#endif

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

#ifdef __cplusplus
}
#endif

#endif
