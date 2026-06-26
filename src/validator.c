#include "cork/validator.h"
#include "cork/compat.h"
#include "cork/decoder.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

cork_status cork_validator_init(cork_validation_context *ctx, const cork_schema *schema) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->schema = schema;
    ctx->max_depth = CORK_VALIDATOR_MAX_DEPTH;
    ctx->fail_fast = false;
    return CORK_OK;
}

void cork_validator_reset(cork_validation_context *ctx) {
    ctx->error_count = 0;
    ctx->current_depth = 0;
    ctx->fields_checked = 0;
    ctx->warnings = 0;
}

void cork_validator_add_error(cork_validation_context *ctx, cork_validator_severity sev, uint32_t field, const char *fmt, ...) {
    if (ctx->error_count >= CORK_VALIDATOR_MAX_ERRORS) return;

    cork_validation_error *err = &ctx->errors[ctx->error_count];
    err->severity = sev;
    err->field_number = field;
    err->line = 0;
    err->code = ctx->error_count;

    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err->message, sizeof(err->message), fmt, ap);
    va_end(ap);

    ctx->error_count++;
    if (sev == CORK_VAL_ERROR || sev == CORK_VAL_FATAL) {
        ctx->fields_checked++;
    } else {
        ctx->warnings++;
    }
}

const cork_validation_error *cork_validator_get_errors(const cork_validation_context *ctx, uint32_t *count) {
    if (count) *count = ctx->error_count;
    return ctx->errors;
}

bool cork_validator_has_errors(const cork_validation_context *ctx) {
    return ctx->error_count > 0;
}

cork_status cork_validator_check_field(const cork_validation_context *ctx, const cork_field_value *fv, const cork_field_def *def) {
    if (!def) return CORK_OK;

    if (fv->field_type != def->field_type) {
        return CORK_ERR_TYPE;
    }

    if (def->max_length > 0 && fv->length > def->max_length) {
        return CORK_ERR_OVERFLOW;
    }

    return CORK_OK;
}

cork_status cork_validator_check_constraints(const cork_validation_context *ctx, const cork_field_value *fv, cork_constraint *constraints, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        cork_constraint *c = &constraints[i];

        switch (c->constraint_type) {
            case 0: {
                if (fv->length > c->value.max_length) {
                    return CORK_ERR_OVERFLOW;
                }
                break;
            }
            case 1: {
                if (fv->length < c->value.min_length) {
                    return CORK_ERR_INVALID;
                }
                break;
            }
            case 2: {
                if (fv->field_type == CORK_FIELD_INT32 || fv->field_type == CORK_FIELD_INT64) {
                    int64_t val = (int64_t)fv->value.varint_val;
                    if (val < (int64_t)c->value.min_value || val > (int64_t)c->value.max_value) {
                        return CORK_ERR_INVALID;
                    }
                }
                break;
            }
            case 3: {
                bool found = false;
                for (uint32_t j = 0; j < c->value.enum_values.count; j++) {
                    if (fv->value.varint_val == c->value.enum_values.values[j]) {
                        found = true;
                        break;
                    }
                }
                if (!found) return CORK_ERR_INVALID;
                break;
            }
            default:
                break;
        }
    }
    return CORK_OK;
}

cork_status cork_validator_validate_message(const cork_validation_context *ctx, const cork_message *msg) {
    if (!msg || !ctx->schema) return CORK_ERR_INVALID;

    for (uint32_t i = 0; i < msg->field_count; i++) {
        const cork_field_value *fv = &msg->fields[i];
        const cork_field_def *def = cork_schema_lookup(ctx->schema, fv->field_number);

        if (def) {
            cork_status status = cork_validator_check_field(ctx, fv, def);
            if (status != CORK_OK) {
                return status;
            }
        }
    }

    return CORK_OK;
}

cork_status cork_validator_validate_ast(const cork_validation_context *ctx, const cork_ast *ast) {
    if (!ast || !ast->root) return CORK_ERR_INVALID;

    for (uint32_t i = 0; i < ast->root->child_count; i++) {
        cork_ast_node *child = ast->root->children[i];
        const cork_field_def *def = cork_schema_lookup(ctx->schema, child->field_number);
        if (def && child->field_type != def->field_type) {
            return CORK_ERR_TYPE;
        }
    }

    return CORK_OK;
}

cork_status cork_validator_validate_schema(const cork_validation_context *ctx, const cork_schema *schema) {
    for (uint32_t i = 0; i < schema->field_count; i++) {
        const cork_field_def *def = &schema->fields[i];
        if (def->field_type > CORK_FIELD_RESOURCE && def->field_type != CORK_FIELD_MESSAGE) {
            cork_validator_add_error((cork_validation_context *)ctx, CORK_VAL_ERROR, def->field_number, "Unknown field type %u", def->field_type);
        }
    }
    return cork_validator_has_errors(ctx) ? CORK_ERR_INVALID : CORK_OK;
}

cork_status cork_validator_validate_packed(const cork_validation_context *ctx, const void *data, uint32_t len, uint32_t field_number) {
    (void)field_number;
    cork_reader rd;
    cork_reader_init(&rd, data, len);
    uint32_t count = 0;
    while (cork_reader_remaining(&rd) > 0) {
        uint64_t val;
        cork_status status = cork_reader_read_varint(&rd, &val);
        if (status != CORK_OK) {
            cork_validator_add_error((cork_validation_context *)ctx, CORK_VAL_ERROR, field_number, "Truncated packed field");
            return status;
        }
        count++;
    }
    if (count > CORK_MAX_FIELDS) {
        cork_validator_add_error((cork_validation_context *)ctx, CORK_VAL_WARNING, field_number, "Large packed array: %u elements", count);
    }
    return CORK_OK;
}

cork_status cork_validator_check_required_fields(const cork_validation_context *ctx, const cork_message *msg, const uint32_t *required, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        bool found = false;
        for (uint32_t j = 0; j < msg->field_count; j++) {
            if (msg->fields[j].field_number == required[i]) {
                found = true;
                break;
            }
        }
        if (!found) {
            cork_validator_add_error((cork_validation_context *)ctx, CORK_VAL_ERROR, required[i], "Required field %u missing", required[i]);
        }
    }
    return cork_validator_has_errors(ctx) ? CORK_ERR_NOT_FOUND : CORK_OK;
}

cork_status cork_validator_validate_constraint_set(const cork_validation_context *ctx, const cork_field_value *fv, cork_constraint *constraints, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        cork_status status = cork_validator_check_constraints(ctx, fv, &constraints[i], 1);
        if (status != CORK_OK) {
            cork_validator_add_error((cork_validation_context *)ctx, CORK_VAL_ERROR, fv->field_number, "Constraint %u failed", i);
            if (ctx->fail_fast) return status;
        }
    }
    return cork_validator_has_errors(ctx) ? CORK_ERR_INVALID : CORK_OK;
}

const char *cork_validator_format_error(const cork_validation_error *err, char *buf, uint32_t len) {
    const char *severity = "INFO";
    switch (err->severity) {
        case CORK_VAL_WARNING: severity = "WARN"; break;
        case CORK_VAL_ERROR: severity = "ERROR"; break;
        case CORK_VAL_FATAL: severity = "FATAL"; break;
        default: break;
    }
    cork_snprintf(buf, len, "[%s] Field %u: %s", severity, err->field_number, err->message);
    return buf;
}

void cork_validator_clear_errors(cork_validation_context *ctx) {
    ctx->error_count = 0;
    ctx->warnings = 0;
}

void cork_validator_set_max_depth(cork_validation_context *ctx, uint32_t max_depth) {
    ctx->max_depth = max_depth;
}

uint32_t cork_validator_get_warning_count(const cork_validation_context *ctx) {
    return ctx->warnings;
}

uint32_t cork_validator_get_error_count(const cork_validation_context *ctx) {
    return ctx->error_count;
}

cork_status cork_validator_set_fail_fast(cork_validation_context *ctx, bool fail_fast) {
    ctx->fail_fast = fail_fast;
    return CORK_OK;
}

cork_status cork_validator_validate_message_deep(const cork_validation_context *ctx, const cork_message *msg) {
    cork_status status = cork_validator_validate_message(ctx, msg);
    if (status != CORK_OK) return status;
    for (uint32_t i = 0; i < msg->field_count; i++) {
        if (msg->fields[i].field_type == CORK_FIELD_MESSAGE && msg->fields[i].wire_type == CORK_WIRE_LENGTH) {
            cork_validation_context sub_ctx;
            cork_validator_init(&sub_ctx, ctx->schema);
            cork_message sub_msg;
            cork_buffer sub_pool;
            cork_buffer_init(&sub_pool);
            cork_message_init(&sub_msg, &sub_pool);
            cork_decoder_state state;
            cork_decoder_state_reset(&state, ctx->schema, &sub_msg, &sub_pool);
            cork_reader rd;
            cork_reader_init(&rd, msg->fields[i].value.bytes.data, msg->fields[i].value.bytes.data_len);
            status = cork_decoder_decode_field(&rd, &state);
            if (status == CORK_OK) {
                status = cork_validator_validate_message_deep(&sub_ctx, &sub_msg);
            }
            cork_message_destroy(&sub_msg);
        }
    }
    return status;
}



/* end of validator.c */
