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
