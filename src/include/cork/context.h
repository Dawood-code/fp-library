#ifndef CORK_CONTEXT_H
#define CORK_CONTEXT_H

#include "cork/types.h"
#include "cork/session.h"
#include "cork/schema.h"
#include "cork/buffer.h"
#include "cork/message.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_context {
    cork_session **sessions;
    uint32_t session_count;
    uint32_t session_capacity;
    cork_schema *schema;
    cork_buffer *work_buf;
    cork_buffer *message_buf;
    uint32_t total_messages;
    uint32_t total_errors;
    cork_message *last_message;
    bool owns_sessions;
} cork_context;

cork_status cork_context_init(cork_context *ctx);
void cork_context_destroy(cork_context *ctx);
cork_status cork_context_register_session(cork_context *ctx, cork_session *session);
cork_session *cork_context_find_session(const cork_context *ctx, cork_session_id sid);
cork_status cork_context_process_payload(cork_context *ctx, uint8_t payload_type, const void *data, uint32_t len);
cork_message *cork_context_last_message(const cork_context *ctx);

#ifdef __cplusplus
}
#endif

#endif
