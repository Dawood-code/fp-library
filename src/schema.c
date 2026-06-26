#include "cork/schema.h"
#include <stdlib.h>
#include <string.h>

cork_status cork_schema_init(cork_schema *schema) {
    schema->fields = NULL;
    schema->field_count = 0;
    schema->field_capacity = 0;
    schema->xor_key = 0xA5A5A5A5;
    schema->version = 1;
    return CORK_OK;
}

void cork_schema_destroy(cork_schema *schema) {
    free(schema->fields);
    schema->fields = NULL;
    schema->field_count = 0;
    schema->field_capacity = 0;
}

cork_status cork_schema_add_field(cork_schema *schema, uint32_t field_number, uint32_t field_type, uint32_t max_length) {
    if (schema->field_count >= schema->field_capacity) {
        uint32_t new_cap = schema->field_capacity ? schema->field_capacity * 2 : 16;
        cork_field_def *new_fields = (cork_field_def *)realloc(schema->fields, new_cap * sizeof(cork_field_def));
        if (!new_fields) return CORK_ERR_NOMEM;
        schema->fields = new_fields;
        schema->field_capacity = new_cap;
    }

    cork_field_def *def = &schema->fields[schema->field_count];
    def->field_number = field_number;
    def->field_type = field_type;
    def->max_length = max_length;
    def->flags = 0;
    schema->field_count++;

    return CORK_OK;
}

const cork_field_def *cork_schema_lookup(const cork_schema *schema, uint32_t field_number) {
    for (uint32_t i = 0; i < schema->field_count; i++) {
        if (schema->fields[i].field_number == field_number) {
            return &schema->fields[i];
        }
    }
    return NULL;
}

cork_status cork_schema_merge(cork_schema *schema, const cork_schema *other) {
    for (uint32_t i = 0; i < other->field_count; i++) {
        const cork_field_def *existing = cork_schema_lookup(schema, other->fields[i].field_number);
        if (existing) {
            cork_field_def *def = NULL;
            for (uint32_t j = 0; j < schema->field_count; j++) {
                if (schema->fields[j].field_number == other->fields[i].field_number) {
                    def = &schema->fields[j];
                    break;
                }
            }
            if (def) {
                def->max_length = other->fields[i].max_length;
                if (other->fields[i].field_type < CORK_FIELD_RESOURCE) {
                    def->field_type = other->fields[i].field_type;
                }
            }
        } else {
            cork_status status = cork_schema_add_field(schema, other->fields[i].field_number, other->fields[i].field_type, other->fields[i].max_length);
            if (status != CORK_OK) return status;
        }
    }
    return CORK_OK;
}
