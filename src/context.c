#include "cork/context.h"
#include "cork/parser.h"
#include "cork/encoder.h"
#include <stdlib.h>
#include <string.h>

cork_status cork_context_init(cork_context *ctx) {
    memset(ctx, 0, sizeof(*ctx));

    ctx->schema = (cork_schema *)malloc(sizeof(cork_schema));
    ctx->work_buf = (cork_buffer *)malloc(sizeof(cork_buffer));
    ctx->message_buf = (cork_buffer *)malloc(sizeof(cork_buffer));

    if (!ctx->schema || !ctx->work_buf || !ctx->message_buf) {
        free(ctx->schema);
        free(ctx->work_buf);
        free(ctx->message_buf);
        return CORK_ERR_NOMEM;
    }

    cork_schema_init(ctx->schema);
    cork_buffer_init(ctx->work_buf);
    cork_buffer_init(ctx->message_buf);

    ctx->sessions = NULL;
    ctx->session_count = 0;
    ctx->session_capacity = 0;
    ctx->total_messages = 0;
    ctx->total_errors = 0;
    ctx->last_message = NULL;
    ctx->owns_sessions = true;

    return CORK_OK;
}

void cork_context_destroy(cork_context *ctx) {
    if (ctx->owns_sessions) {
        for (uint32_t i = 0; i < ctx->session_count; i++) {
            if (ctx->sessions[i]) {
                cork_session_destroy(ctx->sessions[i]);
            }
        }
    }
    free(ctx->sessions);

    cork_schema_destroy(ctx->schema);
    free(ctx->schema);

    cork_buffer_destroy(ctx->work_buf);
    free(ctx->work_buf);
    cork_buffer_destroy(ctx->message_buf);
    free(ctx->message_buf);

    ctx->sessions = NULL;
    ctx->session_count = 0;
    ctx->session_capacity = 0;
}

cork_status cork_context_register_session(cork_context *ctx, cork_session *session) {
    if (ctx->session_count >= ctx->session_capacity) {
        uint32_t new_cap = ctx->session_capacity ? ctx->session_capacity * 2 : 8;
        cork_session **new_sessions = (cork_session **)realloc(ctx->sessions, new_cap * sizeof(cork_session *));
        if (!new_sessions) return CORK_ERR_NOMEM;
        ctx->sessions = new_sessions;
        ctx->session_capacity = new_cap;
    }

    ctx->sessions[ctx->session_count++] = session;
    return CORK_OK;
}

cork_session *cork_context_find_session(const cork_context *ctx, cork_session_id sid) {
    for (uint32_t i = 0; i < ctx->session_count; i++) {
        if (ctx->sessions[i] && ctx->sessions[i]->session_id == sid && !ctx->sessions[i]->destroyed) {
            return ctx->sessions[i];
        }
    }
    return NULL;
}

cork_status cork_context_process_payload(cork_context *ctx, uint8_t payload_type, const void *data, uint32_t len) {
    cork_buffer_clear(ctx->message_buf);

    cork_reader rd;
    cork_reader_init(&rd, data, len);

    cork_message msg;
    cork_status status = cork_message_init(&msg, ctx->message_buf);
    if (status != CORK_OK) return status;

    status = cork_message_decode(&msg, &rd, ctx->schema, 0);

    if (status == CORK_OK) {
        ctx->total_messages++;
        ctx->last_message = &msg;

        if (ctx->session_count > 0) {
            cork_session *sess = ctx->sessions[0];
            if (sess && !sess->destroyed) {
                cork_message_resolve_resources(&msg, (void *)sess);
            }
        }
    } else {
        ctx->total_errors++;
    }

    cork_message_destroy(&msg);
    ctx->last_message = NULL;

    return status;
}

cork_message *cork_context_last_message(const cork_context *ctx) {
    return ctx->last_message;
}

cork_status cork_context_set_schema(cork_context *ctx, cork_schema *schema) {
    if (ctx->schema) cork_schema_destroy(ctx->schema);
    ctx->schema = schema;
    return CORK_OK;
}

cork_schema *cork_context_get_schema(const cork_context *ctx) {
    return ctx->schema;
}

cork_status cork_context_process_framed(cork_context *ctx, const void *data, uint32_t len) {
    cork_parser parser;
    cork_status status = cork_parser_init(&parser);
    if (status != CORK_OK) return status;
    parser.active_schema = ctx->schema;
    status = cork_parser_feed(&parser, data, len);
    cork_parser_destroy(&parser);
    return status;
}

cork_status cork_context_process_raw(cork_context *ctx, const void *data, uint32_t len) {
    return cork_context_process_payload(ctx, CORK_PAYLOAD_MESSAGE, data, len);
}

uint32_t cork_context_message_count(const cork_context *ctx) {
    return ctx->total_messages;
}

uint32_t cork_context_error_count(const cork_context *ctx) {
    return ctx->total_errors;
}

cork_status cork_context_reset(cork_context *ctx) {
    cork_buffer_clear(ctx->work_buf);
    cork_buffer_clear(ctx->message_buf);
    ctx->total_messages = 0;
    ctx->total_errors = 0;
    ctx->last_message = NULL;
    return CORK_OK;
}

cork_status cork_context_clear_sessions(cork_context *ctx) {
    for (uint32_t i = 0; i < ctx->session_count; i++) {
        if (ctx->sessions[i]) {
            cork_session_destroy(ctx->sessions[i]);
            ctx->sessions[i] = NULL;
        }
    }
    ctx->session_count = 0;
    return CORK_OK;
}

cork_status cork_context_get_stats(const cork_context *ctx, uint32_t *msgs, uint32_t *errs, uint32_t *sessions) {
    if (msgs) *msgs = ctx->total_messages;
    if (errs) *errs = ctx->total_errors;
    if (sessions) *sessions = ctx->session_count;
    return CORK_OK;
}

cork_status cork_context_merge(cork_context *ctx, const cork_context *other) {
    for (uint32_t i = 0; i < other->session_count; i++) {
        if (other->sessions[i]) {
            cork_context_register_session(ctx, other->sessions[i]);
        }
    }
    if (other->schema && other->schema->field_count > 0) {
        cork_schema_merge(ctx->schema, other->schema);
    }
    return CORK_OK;
}

cork_status cork_context_set_userdata(cork_context *ctx, void *userdata) {
    ctx->userdata = userdata;
    return CORK_OK;
}

void *cork_context_get_userdata(const cork_context *ctx) {
    return ctx->userdata;
}

cork_session *cork_context_find_session(const cork_context *ctx, cork_session_id sid) {
    for (uint32_t i = 0; i < ctx->session_count; i++) {
        if (ctx->sessions[i] && ctx->sessions[i]->session_id == sid)
            return ctx->sessions[i];
    }
    return NULL;
}

bool cork_context_has_session(const cork_context *ctx, cork_session_id sid) {
    return cork_context_find_session(ctx, sid) != NULL;
}

cork_status cork_context_remove_session(cork_context *ctx, cork_session_id sid) {
    for (uint32_t i = 0; i < ctx->session_count; i++) {
        if (ctx->sessions[i] && ctx->sessions[i]->session_id == sid) {
            cork_session_destroy(ctx->sessions[i]);
            ctx->sessions[i] = ctx->sessions[ctx->session_count - 1];
            ctx->session_count--;
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}

cork_status cork_context_process_frames(cork_context *ctx, const void *data, uint32_t len, uint32_t *processed) {
    cork_parser parser;
    cork_status status = cork_parser_init(&parser);
    if (status != CORK_OK) return status;
    parser.active_schema = ctx->schema;
    status = cork_parser_feed(&parser, data, len);
    if (status == CORK_OK) {
        ctx->total_messages += parser.parse_count;
    }
    if (processed) *processed = len;
    cork_parser_destroy(&parser);
    return status;
}

cork_status cork_context_get_session_ids(const cork_context *ctx, cork_session_id *ids, uint32_t *count) {
    uint32_t max = *count;
    *count = 0;
    for (uint32_t i = 0; i < ctx->session_count && *count < max; i++) {
        if (ctx->sessions[i]) {
            ids[*count] = ctx->sessions[i]->session_id;
            (*count)++;
        }
    }
    return CORK_OK;
}

cork_status cork_context_set_last_error(cork_context *ctx, cork_status err) {
    ctx->last_error = err;
    ctx->total_errors++;
    return CORK_OK;
}

cork_status cork_context_last_error(const cork_context *ctx) {
    return ctx->last_error;
}

cork_status cork_context_process_payload(cork_context *ctx, cork_payload_type type, const void *data, uint32_t len) {
    cork_session session;
    cork_status status = cork_session_create(&session, ctx->next_session_id);
    if (status != CORK_OK) return status;
    ctx->next_session_id++;
    cork_reader rd;
    cork_reader_init(&rd, data, len);
    status = cork_session_deserialize(&session, &rd);
    if (status == CORK_OK) {
        ctx->total_messages++;
        ctx->last_message = session.last_message;
    } else {
        ctx->total_errors++;
    }
    cork_context_register_session(ctx, session);
    return status;
}

cork_status cork_context_register_session(cork_context *ctx, cork_session *session) {
    if (ctx->session_count >= 32) return CORK_ERR_OVERFLOW;
    ctx->sessions[ctx->session_count] = session;
    ctx->session_count++;
    return CORK_OK;
}

cork_status cork_context_begin_transaction(cork_context *ctx) {
    cork_session *s = cork_context_find_session(ctx, ctx->next_session_id - 1);
    if (s) return cork_session_begin_transaction(s);
    return CORK_ERR_NOT_FOUND;
}

cork_status cork_context_commit_transaction(cork_context *ctx) {
    cork_session *s = cork_context_find_session(ctx, ctx->next_session_id - 1);
    if (s) return cork_session_commit_transaction(s);
    return CORK_ERR_NOT_FOUND;
}

cork_status cork_context_rollback_transaction(cork_context *ctx) {
    cork_session *s = cork_context_find_session(ctx, ctx->next_session_id - 1);
    if (s) return cork_session_rollback_transaction(s);
    return CORK_ERR_NOT_FOUND;
}

void cork_context_set_next_session_id(cork_context *ctx, cork_session_id sid) {
    ctx->next_session_id = sid;
}

cork_session_id cork_context_next_session_id(const cork_context *ctx) {
    return ctx->next_session_id;
}

cork_status cork_context_get_last_message(cork_context *ctx, const cork_message **msg) {
    if (!ctx->last_message) return CORK_ERR_NOT_FOUND;
    *msg = ctx->last_message;
    return CORK_OK;
}

bool cork_context_has_errors(const cork_context *ctx) {
    return ctx->total_errors > 0;
}

cork_status cork_context_create(cork_context *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    cork_buffer_init(&ctx->work_buf);
    cork_buffer_init(&ctx->message_buf);
    cork_schema_init(&ctx->schema_storage);
    ctx->schema = &ctx->schema_storage;
    ctx->next_session_id = 1;
    ctx->total_messages = 0;
    ctx->total_errors = 0;
    ctx->last_error = CORK_OK;
    ctx->userdata = NULL;
    return CORK_OK;
}

void cork_context_destroy(cork_context *ctx) {
    cork_context_clear_sessions(ctx);
    cork_buffer_destroy(&ctx->work_buf);
    cork_buffer_destroy(&ctx->message_buf);
    cork_schema_destroy(&ctx->schema_storage);
}

cork_status cork_context_set_error(cork_context *ctx, cork_status error) {
    ctx->last_error = error;
    if (error != CORK_OK) ctx->total_errors++;
    return error;
}

cork_status cork_context_process_message_raw(cork_context *ctx, const void *data, uint32_t len) {
    return cork_context_process_frames(ctx, data, len, NULL);
}

cork_status cork_context_process_list(cork_context *ctx, cork_message *msgs, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        cork_encode_message(&msgs[i], &ctx->message_buf);
    }
    cork_status status = cork_context_process_frames(ctx, ctx->message_buf.data, ctx->message_buf.offset, NULL);
    cork_buffer_clear(&ctx->message_buf);
    return status;
}
