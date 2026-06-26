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
    cork_session_id next_session_id;
    cork_schema schema_storage;
    cork_status last_error;
    void *userdata;
} cork_context;

cork_status cork_context_init(cork_context *ctx);
void cork_context_destroy(cork_context *ctx);
cork_status cork_context_register_session(cork_context *ctx, cork_session *session);
cork_session *cork_context_find_session(const cork_context *ctx, cork_session_id sid);
cork_status cork_context_process_payload(cork_context *ctx, uint8_t payload_type, const void *data, uint32_t len);
cork_message *cork_context_last_message(const cork_context *ctx);

cork_status cork_context_set_schema(cork_context *ctx, cork_schema *schema);
cork_schema *cork_context_get_schema(const cork_context *ctx);
cork_status cork_context_process_framed(cork_context *ctx, const void *data, uint32_t len);
cork_status cork_context_process_raw(cork_context *ctx, const void *data, uint32_t len);
uint32_t cork_context_message_count(const cork_context *ctx);
uint32_t cork_context_error_count(const cork_context *ctx);
cork_status cork_context_reset(cork_context *ctx);
cork_status cork_context_clear_sessions(cork_context *ctx);
cork_status cork_context_get_stats(const cork_context *ctx, uint32_t *msgs, uint32_t *errs, uint32_t *sessions);
cork_status cork_context_merge(cork_context *ctx, const cork_context *other);
cork_status cork_context_set_userdata(cork_context *ctx, void *userdata);
void *cork_context_get_userdata(const cork_context *ctx);
cork_session *cork_context_find_session(const cork_context *ctx, cork_session_id sid);
bool cork_context_has_session(const cork_context *ctx, cork_session_id sid);
cork_status cork_context_remove_session(cork_context *ctx, cork_session_id sid);
cork_status cork_context_process_frames(cork_context *ctx, const void *data, uint32_t len, uint32_t *processed);
cork_status cork_context_get_session_ids(const cork_context *ctx, cork_session_id *ids, uint32_t *count);
cork_status cork_context_set_last_error(cork_context *ctx, cork_status err);
cork_status cork_context_last_error(const cork_context *ctx);

#ifdef __cplusplus
}
#endif

#endif



/* end of context.h */


