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
