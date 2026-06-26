#include "cork/decoder.h"
#include "cork/message.h"
#include <string.h>
#include <stdlib.h>

static cork_status cork_decoder_read_tag(cork_reader *rd, uint32_t *field_number, uint32_t *wire_type) {
    uint64_t tag;
    cork_status status = cork_reader_read_varint(rd, &tag);
    if (status != CORK_OK) return status;
    *field_number = (uint32_t)(tag >> 3);
    *wire_type = (uint32_t)(tag & 0x07);
    if (*wire_type == 3 || *wire_type == 4) return CORK_ERR_CORRUPT;
    return CORK_OK;
}

cork_status cork_decoder_decode_message_header(cork_reader *rd, uint32_t *message_size) {
    uint64_t size_val;
    cork_status status = cork_reader_read_varint(rd, &size_val);
    if (status != CORK_OK) return status;
    *message_size = (uint32_t)size_val;
    if (*message_size > cork_reader_remaining(rd)) return CORK_ERR_TRUNCATED;
    return CORK_OK;
}

cork_status cork_decoder_decode_length_delimited(cork_reader *rd, cork_decoder_state *state, uint32_t field_number) {
    uint64_t len_val;
    cork_status status = cork_reader_read_varint(rd, &len_val);
    if (status != CORK_OK) return status;
    uint32_t len = (uint32_t)len_val;

    if ((uint64_t)rd->offset + (uint64_t)len > (uint64_t)rd->size) return CORK_ERR_TRUNCATED;

    const cork_field_def *def = NULL;
    if (state->schema) {
        def = cork_schema_lookup(state->schema, field_number);
    }

    uint32_t field_type = CORK_FIELD_BYTES;
    if (def) field_type = def->field_type;

    cork_field_value *fv = cork_message_add_field(state->output);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->wire_type = CORK_WIRE_LENGTH;
    fv->field_type = field_type;
    fv->length = len;

    if (field_type == CORK_FIELD_MESSAGE) {
        cork_reader sub = cork_reader_slice(rd, len);
        if (sub.size == 0 && len > 0) return CORK_ERR_TRUNCATED;
        return cork_decoder_decode_nested(&sub, state, field_number);
    }

    fv->value.bytes.data_len = len;
    if (state->pool) {
        uint32_t pool_off = state->pool->offset;
        cork_buffer_write_bytes(state->pool, rd->data + rd->offset, len);
        fv->value.bytes.data = state->pool->data + pool_off;
    } else {
        fv->value.bytes.data = rd->data + rd->offset;
    }
    rd->offset += len;

    if (field_type == CORK_FIELD_RESOURCE && len >= 8) {
        const uint8_t *rdata = (const uint8_t *)fv->value.bytes.data;
        cork_resource_ref *ref = (cork_resource_ref *)calloc(1, sizeof(cork_resource_ref));
        if (ref) {
            ref->res_id = (uint32_t)rdata[0] | ((uint32_t)rdata[1] << 8);
            ref->sess_id = (uint32_t)rdata[4] | ((uint32_t)rdata[5] << 8) | ((uint32_t)rdata[6] << 16) | ((uint32_t)rdata[7] << 24);
            ref->ref_count = 1;
            ref->resolved_ptr = NULL;
            ref->ptr_size = 0;
            fv->value.res.resource = ref;
        }
    }

    return CORK_OK;
}

cork_status cork_decoder_decode_nested(cork_reader *rd, cork_decoder_state *state, uint32_t field_number) {
    (void)field_number;

    if (rd->size > state->remaining) return CORK_ERR_TRUNCATED;

    cork_reader sub;
    sub.data = rd->data;
    sub.size = rd->size;
    sub.offset = 0;

    cork_message *nested_msg = state->output;
    return cork_message_decode(nested_msg, &sub, state->schema, state->depth + 1);
}

cork_status cork_decoder_decode_primitive(cork_reader *rd, cork_decoder_state *state, uint32_t field_number, uint32_t wire_type) {
    cork_field_value *fv = cork_message_add_field(state->output);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->wire_type = wire_type;

    switch (wire_type) {
        case CORK_WIRE_VARINT: {
            if (cork_reader_remaining(rd) < 1) return CORK_ERR_TRUNCATED;
            uint64_t val;
            cork_status status = cork_reader_read_varint(rd, &val);
            if (status != CORK_OK) return status;
            fv->value.varint_val = val;
            fv->field_type = CORK_FIELD_INT64;
            fv->length = 0;
            break;
        }
        case CORK_WIRE_FIXED32: {
            if (cork_reader_remaining(rd) < 4) return CORK_ERR_TRUNCATED;
            uint32_t val;
            cork_status status = cork_reader_read_fixed32(rd, &val);
            if (status != CORK_OK) return status;
            fv->value.fixed32_val = val;
            fv->field_type = CORK_FIELD_FLOAT;
            fv->length = 4;
            break;
        }
        case CORK_WIRE_FIXED64: {
            if (cork_reader_remaining(rd) < 8) return CORK_ERR_TRUNCATED;
            uint64_t val = 0;
            const void *ptr;
            cork_status status = cork_reader_read_bytes(rd, 8, &ptr);
            if (status != CORK_OK) return status;
            for (int i = 0; i < 8; i++) {
                val |= ((uint64_t)((const uint8_t *)ptr)[i]) << (i * 8);
            }
            fv->value.fixed64_val = val;
            fv->field_type = CORK_FIELD_DOUBLE;
            fv->length = 8;
            break;
        }
        default:
            return CORK_ERR_CORRUPT;
    }
    return CORK_OK;
}

cork_status cork_decoder_decode_resource_ref(cork_reader *rd, cork_decoder_state *state, uint32_t field_number) {
    uint64_t res_val;
    cork_status status = cork_reader_read_varint(rd, &res_val);
    if (status != CORK_OK) return status;

    cork_field_value *fv = cork_message_add_field(state->output);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->wire_type = CORK_WIRE_VARINT;
    fv->field_type = CORK_FIELD_RESOURCE;
    fv->length = 0;
    fv->value.varint_val = res_val;

    cork_resource_ref *ref = (cork_resource_ref *)calloc(1, sizeof(cork_resource_ref));
    if (ref) {
        ref->res_id = (uint32_t)res_val;
        ref->sess_id = 0;
        ref->ref_count = 1;
        ref->resolved_ptr = NULL;
        ref->ptr_size = 0;
        fv->value.res.resource = ref;
    }

    return CORK_OK;
}

cork_status cork_decoder_decode_field(cork_reader *rd, cork_decoder_state *state) {
    if (cork_reader_remaining(rd) < 1) return CORK_ERR_TRUNCATED;
    if (state->depth > CORK_MAX_NESTING) return CORK_ERR_DEPTH;
    if (state->field_count >= CORK_MAX_FIELDS) return CORK_OK;

    uint32_t field_number;
    uint32_t wire_type;
    cork_status status = cork_decoder_read_tag(rd, &field_number, &wire_type);
    if (status != CORK_OK) return status;

    if (field_number == 0) return CORK_ERR_CORRUPT;

    const cork_field_def *def = NULL;
    if (state->schema) {
        def = cork_schema_lookup(state->schema, field_number);
    }

    if (def && def->field_type == CORK_FIELD_RESOURCE && wire_type == CORK_WIRE_VARINT) {
        return cork_decoder_decode_resource_ref(rd, state, field_number);
    }

    switch (wire_type) {
        case CORK_WIRE_LENGTH:
            return cork_decoder_decode_length_delimited(rd, state, field_number);
        case CORK_WIRE_VARINT:
        case CORK_WIRE_FIXED32:
        case CORK_WIRE_FIXED64:
            return cork_decoder_decode_primitive(rd, state, field_number, wire_type);
        default:
            return cork_reader_skip_field(rd, wire_type);
    }
}

cork_status cork_decoder_decode(cork_reader *rd, const cork_schema *schema, cork_message *output, cork_buffer *pool) {
    cork_decoder_state state;
    state.schema = schema;
    state.remaining = cork_reader_remaining(rd);
    state.depth = 0;
    state.nesting_budget = CORK_MAX_NESTING;
    state.field_count = 0;
    state.output = output;
    state.pool = pool;

    while (cork_reader_remaining(rd) > 0 && state.field_count < CORK_MAX_FIELDS) {
        cork_status status = cork_decoder_decode_field(rd, &state);
        if (status != CORK_OK) return status;
        state.field_count++;
    }

    return CORK_OK;
}

cork_status cork_decoder_skip_unknown(cork_reader *rd, cork_decoder_state *state, uint32_t wire_type) {
    (void)state;
    return cork_reader_skip_field(rd, wire_type);
}

cork_status cork_decoder_decode_packed(cork_reader *rd, cork_decoder_state *state, uint32_t field_number, uint32_t wire_type) {
    (void)wire_type;
    uint64_t len_val;
    cork_status status = cork_reader_read_varint(rd, &len_val);
    if (status != CORK_OK) return status;
    uint32_t len = (uint32_t)len_val;
    if ((uint64_t)rd->offset + (uint64_t)len > (uint64_t)rd->size) return CORK_ERR_TRUNCATED;
    uint32_t end = rd->offset + len;

    while (rd->offset < end) {
        cork_field_value *fv = cork_message_add_field(state->output);
        if (!fv) return CORK_ERR_NOMEM;
        fv->field_number = field_number;
        fv->wire_type = CORK_WIRE_VARINT;
        fv->field_type = CORK_FIELD_INT64;
        cork_reader_read_varint(rd, &fv->value.varint_val);
        fv->length = 0;
    }
    return CORK_OK;
}

cork_status cork_decoder_decode_map_entry(cork_reader *rd, cork_decoder_state *state, uint32_t field_number) {
    uint64_t len_val;
    cork_status status = cork_reader_read_varint(rd, &len_val);
    if (status != CORK_OK) return status;
    uint32_t len = (uint32_t)len_val;
    if ((uint64_t)rd->offset + (uint64_t)len > (uint64_t)rd->size) return CORK_ERR_TRUNCATED;
    cork_reader sub = cork_reader_slice(rd, len);
    if (sub.size == 0 && len > 0) return CORK_ERR_TRUNCATED;

    for (int i = 0; i < 2; i++) {
        uint64_t tag;
        cork_reader_read_varint(&sub, &tag);
        uint32_t fn = (uint32_t)(tag >> 3);
        uint32_t wt = tag & 0x07;
        if (wt == CORK_WIRE_VARINT) {
            cork_field_value *fv = cork_message_add_field(state->output);
            if (!fv) return CORK_ERR_NOMEM;
            fv->field_number = field_number;
            fv->wire_type = wt;
            fv->field_type = CORK_FIELD_STRING;
            cork_reader_read_varint(&sub, &fv->value.varint_val);
        }
    }
    return CORK_OK;
}

cork_status cork_decoder_decode_oneof(cork_reader *rd, cork_decoder_state *state, uint32_t field_number) {
    (void)field_number;
    return cork_decoder_decode_field(rd, state);
}

cork_status cork_decoder_decode_enum(cork_reader *rd, cork_decoder_state *state, uint32_t field_number) {
    cork_field_value *fv = cork_message_add_field(state->output);
    if (!fv) return CORK_ERR_NOMEM;
    fv->field_number = field_number;
    fv->wire_type = CORK_WIRE_VARINT;
    fv->field_type = CORK_FIELD_ENUM;
    return cork_reader_read_varint(rd, &fv->value.varint_val);
}

uint32_t cork_decoder_state_depth(const cork_decoder_state *state) {
    return state->depth;
}

uint32_t cork_decoder_state_remaining(const cork_decoder_state *state) {
    return state->remaining;
}

bool cork_decoder_state_is_finished(const cork_decoder_state *state) {
    return state->field_count >= CORK_MAX_FIELDS;
}

cork_status cork_decoder_state_reset(cork_decoder_state *state, const cork_schema *schema, cork_message *output, cork_buffer *pool) {
    state->schema = schema;
    state->remaining = 0;
    state->depth = 0;
    state->nesting_budget = CORK_MAX_NESTING;
    state->field_count = 0;
    state->output = output;
    state->pool = pool;
    return CORK_OK;
}



/* end of decoder.c */
