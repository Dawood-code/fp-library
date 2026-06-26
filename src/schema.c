#include "cork/schema.h"
#include "cork/message.h"
#include "cork/compat.h"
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

cork_status cork_schema_remove_field(cork_schema *schema, uint32_t field_number) {
    for (uint32_t i = 0; i < schema->field_count; i++) {
        if (schema->fields[i].field_number == field_number) {
            schema->fields[i] = schema->fields[schema->field_count - 1];
            schema->field_count--;
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}

void cork_schema_clear(cork_schema *schema) {
    schema->field_count = 0;
}

uint32_t cork_schema_count(const cork_schema *schema) {
    return schema ? schema->field_count : 0;
}

cork_status cork_schema_validate_field(const cork_schema *schema, uint32_t field_number, uint32_t field_type, uint32_t length) {
    const cork_field_def *def = cork_schema_lookup(schema, field_number);
    if (!def) return CORK_ERR_NOT_FOUND;
    if (def->field_type != field_type) return CORK_ERR_TYPE;
    if (def->max_length > 0 && length > def->max_length) return CORK_ERR_OVERFLOW;
    return CORK_OK;
}

cork_status cork_schema_serialize(const cork_schema *schema, cork_buffer *buf) {
    cork_status status = cork_buffer_write_uint32(buf, schema->field_count);
    if (status != CORK_OK) return status;
    for (uint32_t i = 0; i < schema->field_count; i++) {
        cork_buffer_write_varint(buf, schema->fields[i].field_number);
        cork_buffer_write_varint(buf, schema->fields[i].field_type);
        cork_buffer_write_varint(buf, schema->fields[i].max_length);
        cork_buffer_write_varint(buf, schema->fields[i].flags);
    }
    return CORK_OK;
}

cork_status cork_schema_deserialize(cork_schema *schema, cork_reader *rd) {
    uint64_t count;
    cork_status status = cork_reader_read_varint(rd, &count);
    if (status != CORK_OK) return status;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t fn, ft, ml, fl;
        cork_reader_read_varint(rd, &fn);
        cork_reader_read_varint(rd, &ft);
        cork_reader_read_varint(rd, &ml);
        cork_reader_read_varint(rd, &fl);
        cork_schema_add_field(schema, (uint32_t)fn, (uint32_t)ft, (uint32_t)ml);
        if (schema->field_count > 0) schema->fields[schema->field_count - 1].flags = (uint32_t)fl;
    }
    return CORK_OK;
}

const cork_field_def *cork_schema_get(const cork_schema *schema, uint32_t index) {
    if (index >= schema->field_count) return NULL;
    return &schema->fields[index];
}

bool cork_schema_has_field(const cork_schema *schema, uint32_t field_number) {
    return cork_schema_lookup(schema, field_number) != NULL;
}

cork_status cork_schema_set_xor_key(cork_schema *schema, uint32_t key) {
    schema->xor_key = key;
    return CORK_OK;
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

const cork_field_def *cork_schema_lookup_by_type(const cork_schema *schema, uint32_t field_type) {
    for (uint32_t i = 0; i < schema->field_count; i++) {
        if (schema->fields[i].field_type == field_type) {
            return &schema->fields[i];
        }
    }
    return NULL;
}

cork_status cork_schema_clone(const cork_schema *src, cork_schema *dst) {
    cork_schema_init(dst);
    for (uint32_t i = 0; i < src->field_count; i++) {
        cork_schema_add_field(dst, src->fields[i].field_number, src->fields[i].field_type, src->fields[i].max_length);
    }
    dst->xor_key = src->xor_key;
    dst->version = src->version;
    return CORK_OK;
}

bool cork_schema_is_compatible(const cork_schema *a, const cork_schema *b) {
    for (uint32_t i = 0; i < a->field_count; i++) {
        const cork_field_def *bf = cork_schema_lookup(b, a->fields[i].field_number);
        if (bf && bf->field_type != a->fields[i].field_type) return false;
    }
    return true;
}

int cork_schema_diff(const cork_schema *a, const cork_schema *b, cork_buffer *out) {
    int changes = 0;
    for (uint32_t i = 0; i < a->field_count; i++) {
        const cork_field_def *bf = cork_schema_lookup(b, a->fields[i].field_number);
        if (!bf) {
            cork_buffer_write_string(out, "removed:");
            char buf[16]; cork_snprintf(buf, sizeof(buf), "%u ", a->fields[i].field_number);
            cork_buffer_write_string(out, buf);
            changes++;
        } else if (bf->field_type != a->fields[i].field_type) {
            cork_buffer_write_string(out, "changed:");
            char buf[32]; cork_snprintf(buf, sizeof(buf), "%u(%u->%u) ", a->fields[i].field_number, a->fields[i].field_type, bf->field_type);
            cork_buffer_write_string(out, buf);
            changes++;
        }
    }
    for (uint32_t i = 0; i < b->field_count; i++) {
        if (!cork_schema_lookup(a, b->fields[i].field_number)) {
            cork_buffer_write_string(out, "added:");
            char buf[16]; cork_snprintf(buf, sizeof(buf), "%u ", b->fields[i].field_number);
            cork_buffer_write_string(out, buf);
            changes++;
        }
    }
    return changes;
}

cork_status cork_schema_find_supertype(const cork_schema *a, const cork_schema *b, cork_schema *common) {
    cork_schema_init(common);
    for (uint32_t i = 0; i < a->field_count; i++) {
        const cork_field_def *bf = cork_schema_lookup(b, a->fields[i].field_number);
        if (bf && bf->field_type == a->fields[i].field_type) {
            cork_schema_add_field(common, a->fields[i].field_number, a->fields[i].field_type, a->fields[i].max_length);
        }
    }
    return CORK_OK;
}

cork_status cork_schema_validate_message_full(const cork_schema *schema, const cork_message *msg) {
    for (uint32_t i = 0; i < msg->field_count; i++) {
        const cork_field_def *def = cork_schema_lookup(schema, msg->fields[i].field_number);
        if (!def) return CORK_ERR_NOT_FOUND;
        if (def->field_type != msg->fields[i].field_type) return CORK_ERR_TYPE;
        if (def->max_length > 0 && msg->fields[i].length > def->max_length) return CORK_ERR_OVERFLOW;
    }
    return CORK_OK;
}

cork_status cork_schema_copy_field_names(const cork_schema *schema, char **names, uint32_t *count) {
    if (!names || !count) return CORK_ERR_INVALID;
    for (uint32_t i = 0; i < schema->field_count && i < *count; i++) {
        cork_snprintf(names[i], 64, "field_%u", schema->fields[i].field_number);
    }
    if (*count > schema->field_count) *count = schema->field_count;
    return CORK_OK;
}

cork_status cork_schema_set_version(cork_schema *schema, uint32_t version) {
    schema->version = version;
    return CORK_OK;
}

cork_status cork_schema_find_field(const cork_schema *schema, cork_field_def *def, uint32_t max_count, uint32_t *count) {
    uint32_t written = 0;
    for (uint32_t i = 0; i < schema->field_count && written < max_count; i++) {
        def[written] = schema->fields[i];
        written++;
    }
    if (count) *count = written;
    return written > 0 ? CORK_OK : CORK_ERR_NOT_FOUND;
}

bool cork_schema_has_field_of_type(const cork_schema *schema, uint32_t field_type) {
    return cork_schema_lookup_by_type(schema, field_type) != NULL;
}

cork_status cork_schema_add_fields(cork_schema *schema, const cork_field_def *defs, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        cork_status status = cork_schema_add_field(schema, defs[i].field_number, defs[i].field_type, defs[i].max_length);
        if (status != CORK_OK) return status;
    }
    return CORK_OK;
}

cork_status cork_schema_validate_field_value(const cork_schema *schema, const cork_field_value *fv) {
    const cork_field_def *def = cork_schema_lookup(schema, fv->field_number);
    if (!def) return CORK_ERR_NOT_FOUND;
    if (def->field_type != fv->field_type) return CORK_ERR_TYPE;
    if (def->max_length > 0 && fv->length > def->max_length) return CORK_ERR_OVERFLOW;
    return CORK_OK;
}



/* end of schema.c */
