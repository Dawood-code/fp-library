#include "cork/message.h"
#include "cork/decoder.h"
#include <stdlib.h>
#include <string.h>

cork_status cork_message_init(cork_message *msg, cork_buffer *pool) {
    memset(msg, 0, sizeof(*msg));
    msg->pool = pool;
    msg->ref_count = 1;
    return CORK_OK;
}

void cork_message_destroy(cork_message *msg) {
    if (!msg) return;
    for (uint32_t i = 0; i < msg->field_count; i++) {
        cork_field_value *fv = &msg->fields[i];
        if (fv->field_type == CORK_FIELD_RESOURCE && fv->value.res.resource) {
            cork_resource_ref *ref = fv->value.res.resource;
            if (ref->ref_count > 0) {
                ref->ref_count--;
            }
            if (ref->ref_count == 0) {
                free(ref);
            }
        }
    }
    free(msg->fields);
    msg->fields = NULL;
    msg->field_count = 0;
    msg->field_capacity = 0;
}

cork_field_value *cork_message_add_field(cork_message *msg) {
    if (msg->field_count >= msg->field_capacity) {
        uint32_t new_cap = msg->field_capacity ? msg->field_capacity * 2 : 16;
        cork_field_value *new_fields = (cork_field_value *)realloc(msg->fields, new_cap * sizeof(cork_field_value));
        if (!new_fields) return NULL;
        msg->fields = new_fields;
        msg->field_capacity = new_cap;
    }

    cork_field_value *fv = &msg->fields[msg->field_count];
    memset(fv, 0, sizeof(*fv));
    msg->field_count++;
    return fv;
}

cork_status cork_message_decode(cork_message *msg, cork_reader *rd, const cork_schema *schema, uint32_t depth) {
    if (depth > CORK_MAX_NESTING) return CORK_ERR_DEPTH;

    cork_decoder_state state;
    state.schema = schema;
    state.remaining = cork_reader_remaining(rd);
    state.depth = depth;
    state.nesting_budget = CORK_MAX_NESTING - depth;
    state.field_count = 0;
    state.output = msg;
    state.pool = msg->pool;

    while (cork_reader_remaining(rd) > 0 && state.field_count < CORK_MAX_FIELDS) {
        cork_status status = cork_decoder_decode_field(rd, &state);
        if (status != CORK_OK) return status;
        state.field_count++;

        if (state.remaining == 0) break;
    }

    return CORK_OK;
}

cork_status cork_message_clone(cork_message *dest, const cork_message *src, cork_buffer *pool) {
    cork_status status = cork_message_init(dest, pool);
    if (status != CORK_OK) return status;

    dest->session_id = src->session_id;

    for (uint32_t i = 0; i < src->field_count; i++) {
        cork_field_value *src_fv = &src->fields[i];
        cork_field_value *dst_fv = cork_message_add_field(dest);
        if (!dst_fv) return CORK_ERR_NOMEM;

        *dst_fv = *src_fv;

        if (dst_fv->field_type == CORK_FIELD_RESOURCE && dst_fv->value.res.resource) {
            dst_fv->value.res.resource->ref_count++;
        }

        if (dst_fv->wire_type == CORK_WIRE_LENGTH &&
            dst_fv->value.bytes.data &&
            dst_fv->value.bytes.data_len > 0) {
            if (pool) {
                uint32_t pool_offset = pool->offset;
                status = cork_buffer_write_bytes(pool, dst_fv->value.bytes.data, dst_fv->value.bytes.data_len);
                if (status != CORK_OK) return status;
                dst_fv->value.bytes.data = pool->data + pool_offset;
            }
        }
    }

    return CORK_OK;
}

cork_status cork_message_resolve_resources(cork_message *msg, void *session_context) {
    (void)session_context;
    for (uint32_t i = 0; i < msg->field_count; i++) {
        cork_field_value *fv = &msg->fields[i];
        if (fv->field_type != CORK_FIELD_RESOURCE) continue;
        if (!fv->value.res.resource) continue;

        cork_resource_ref *ref = fv->value.res.resource;
        if (ref->resolved_ptr) continue;

        ref->resolved_ptr = (void *)(uintptr_t)ref->res_id;
        ref->ptr_size = sizeof(uint32_t);
    }
    return CORK_OK;
}

void cork_message_retain(cork_message *msg) {
    if (msg) msg->ref_count++;
}

void cork_message_release(cork_message *msg) {
    if (!msg) return;
    if (msg->ref_count == 0) return;
    msg->ref_count--;
    if (msg->ref_count == 0) {
        cork_message_destroy(msg);
    }
}

cork_field_value *cork_message_find_field(const cork_message *msg, uint32_t field_number) {
    for (uint32_t i = 0; i < msg->field_count; i++) {
        if (msg->fields[i].field_number == field_number) return &msg->fields[i];
    }
    return NULL;
}

cork_field_value *cork_message_find_field_by_type(const cork_message *msg, uint32_t field_type) {
    for (uint32_t i = 0; i < msg->field_count; i++) {
        if (msg->fields[i].field_type == field_type) return &msg->fields[i];
    }
    return NULL;
}

cork_status cork_message_merge(cork_message *dest, const cork_message *src, uint32_t strategy) {
    for (uint32_t i = 0; i < src->field_count; i++) {
        cork_field_value *existing = cork_message_find_field(dest, src->fields[i].field_number);
        if (existing && strategy == CORK_MERGE_KEEP) continue;
        if (existing && strategy == CORK_MERGE_REPLACE) {
            *existing = src->fields[i];
            continue;
        }
        cork_field_value *fv = cork_message_add_field(dest);
        if (!fv) return CORK_ERR_NOMEM;
        *fv = src->fields[i];
    }
    return CORK_OK;
}

cork_status cork_message_remove_field(cork_message *msg, uint32_t index) {
    if (index >= msg->field_count) return CORK_ERR_BOUNDS;
    msg->fields[index] = msg->fields[msg->field_count - 1];
    msg->field_count--;
    return CORK_OK;
}

cork_status cork_message_remove_field_by_number(cork_message *msg, uint32_t field_number) {
    for (uint32_t i = 0; i < msg->field_count; i++) {
        if (msg->fields[i].field_number == field_number) {
            return cork_message_remove_field(msg, i);
        }
    }
    return CORK_ERR_NOT_FOUND;
}

cork_status cork_message_clear(cork_message *msg) {
    msg->field_count = 0;
    msg->pool_offset = 0;
    return CORK_OK;
}

uint32_t cork_message_field_count(const cork_message *msg) {
    return msg ? msg->field_count : 0;
}

const cork_field_value *cork_message_get_field(const cork_message *msg, uint32_t index) {
    if (index >= msg->field_count) return NULL;
    return &msg->fields[index];
}

cork_status cork_message_set_int(cork_message *msg, uint32_t field_number, int64_t value) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_INT64;
    fv->wire_type = CORK_WIRE_VARINT;
    fv->value.varint_val = (uint64_t)value;
    fv->length = 0;
    return CORK_OK;
}

cork_status cork_message_set_uint(cork_message *msg, uint32_t field_number, uint64_t value) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_UINT64;
    fv->wire_type = CORK_WIRE_VARINT;
    fv->value.varint_val = value;
    fv->length = 0;
    return CORK_OK;
}

cork_status cork_message_set_string(cork_message *msg, uint32_t field_number, const char *str, uint32_t len) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_STRING;
    fv->wire_type = CORK_WIRE_LENGTH;
    fv->value.bytes.data = str;
    fv->value.bytes.data_len = len;
    fv->length = len;
    return CORK_OK;
}

cork_status cork_message_set_bytes(cork_message *msg, uint32_t field_number, const void *data, uint32_t len) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_BYTES;
    fv->wire_type = CORK_WIRE_LENGTH;
    fv->value.bytes.data = data;
    fv->value.bytes.data_len = len;
    fv->length = len;
    return CORK_OK;
}

cork_status cork_message_set_bool(cork_message *msg, uint32_t field_number, bool value) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_BOOL;
    fv->wire_type = CORK_WIRE_VARINT;
    fv->value.varint_val = value ? 1 : 0;
    fv->length = 0;
    return CORK_OK;
}

cork_status cork_message_set_float(cork_message *msg, uint32_t field_number, float value) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_FLOAT;
    fv->wire_type = CORK_WIRE_FIXED32;
    memcpy(&fv->value.fixed32_val, &value, 4);
    fv->length = 4;
    return CORK_OK;
}

cork_status cork_message_set_double(cork_message *msg, uint32_t field_number, double value) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_DOUBLE;
    fv->wire_type = CORK_WIRE_FIXED64;
    memcpy(&fv->value.fixed64_val, &value, 8);
    fv->length = 8;
    return CORK_OK;
}

cork_status cork_message_set_resource(cork_message *msg, uint32_t field_number, cork_resource_id rid, cork_session_id sid) {
    cork_field_value *fv = cork_message_add_field(msg);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->field_type = CORK_FIELD_RESOURCE;
    fv->wire_type = CORK_WIRE_VARINT;
    fv->value.varint_val = rid;
    cork_resource_ref *ref = (cork_resource_ref *)calloc(1, sizeof(cork_resource_ref));
    if (ref) { ref->res_id = rid; ref->sess_id = sid; ref->ref_count = 1; fv->value.res.resource = ref; }
    return CORK_OK;
}

bool cork_message_has_field(const cork_message *msg, uint32_t field_number) {
    return cork_message_find_field(msg, field_number) != NULL;
}

cork_status cork_message_compare(const cork_message *a, const cork_message *b, int *result) {
    if (!a || !b || !result) return CORK_ERR_INVALID;
    if (a->field_count != b->field_count) { *result = a->field_count < b->field_count ? -1 : 1; return CORK_OK; }
    for (uint32_t i = 0; i < a->field_count; i++) {
        cork_field_value *fa = &a->fields[i];
        cork_field_value *fb = cork_message_find_field(b, fa->field_number);
        if (!fb) { *result = 1; return CORK_OK; }
        if (fa->field_type != fb->field_type) { *result = fa->field_type < fb->field_type ? -1 : 1; return CORK_OK; }
        if (fa->value.varint_val != fb->value.varint_val) { *result = fa->value.varint_val < fb->value.varint_val ? -1 : 1; return CORK_OK; }
    }
    *result = 0;
    return CORK_OK;
}

cork_status cork_message_checksum(const cork_message *msg, uint32_t *checksum) {
    if (!msg || !checksum) return CORK_ERR_INVALID;
    *checksum = 0;
    for (uint32_t i = 0; i < msg->field_count; i++) {
        *checksum ^= msg->fields[i].field_number;
        *checksum ^= msg->fields[i].field_type << 8;
        *checksum ^= msg->fields[i].length << 16;
        *checksum ^= (uint32_t)msg->fields[i].value.varint_val;
    }
    return CORK_OK;
}

cork_status cork_message_validate(const cork_message *msg) {
    if (!msg) return CORK_ERR_INVALID;
    if (msg->field_count > CORK_MAX_FIELDS) return CORK_ERR_OVERFLOW;
    for (uint32_t i = 0; i < msg->field_count; i++) {
        if (msg->fields[i].wire_type > CORK_WIRE_FIXED32) return CORK_ERR_INVALID;
    }
    return CORK_OK;
}

bool cork_message_is_empty(const cork_message *msg) {
    return !msg || msg->field_count == 0;
}



/* end of message.c */
