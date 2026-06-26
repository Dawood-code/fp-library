#ifndef CORK_SESSION_H
#define CORK_SESSION_H

#include "cork/types.h"
#include "cork/message.h"
#include "cork/resource.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_transaction {
    uint32_t trans_id;
    uint32_t resource_count;
    cork_resource_id *resource_ids;
    cork_resource **resources;
    uint32_t *old_resource_ids;
    cork_resource **old_resources;
    uint32_t old_count;
    bool active;
    bool committed;
} cork_transaction;

typedef struct cork_session {
    cork_session_id session_id;
    cork_resource **resources;
    cork_resource_id *resource_ids;
    uint32_t resource_count;
    uint32_t resource_capacity;
    cork_transaction *transaction;
    cork_message *pending_message;
    uint32_t ref_count;
    bool destroyed;
} cork_session;

cork_status cork_session_create(cork_session **out, cork_session_id sid);
void cork_session_destroy(cork_session *session);
cork_status cork_session_add_resource(cork_session *session, cork_resource *res, cork_resource_id rid);
cork_status cork_session_remove_resource(cork_session *session, cork_resource_id rid);
cork_resource *cork_session_lookup_resource(const cork_session *session, cork_resource_id rid);
cork_status cork_session_transfer_resource(cork_session *from, cork_session *to, cork_resource_id rid);

cork_status cork_session_begin_transaction(cork_session *session, uint32_t trans_id);
cork_status cork_session_commit_transaction(cork_session *session);
cork_status cork_session_rollback_transaction(cork_session *session);

cork_status cork_session_attach_message(cork_session *session, cork_message *msg);
void cork_session_detach_message(cork_session *session);

cork_status cork_session_serialize(const cork_session *session, cork_buffer *out);
cork_status cork_session_deserialize(cork_session *session, cork_reader *rd);

cork_status cork_session_get_info(const cork_session *session, cork_buffer *info);
cork_status cork_session_list_resources(const cork_session *session, cork_buffer *out);
uint32_t cork_session_resource_count(const cork_session *session);
bool cork_session_has_resource(const cork_session *session, cork_resource_id rid);
cork_status cork_session_resource_stats(const cork_session *session, uint32_t *count, uint32_t *total_size);
cork_session *cork_session_retain(cork_session *session);
void cork_session_release(cork_session *session);
cork_status cork_session_set_metadata(cork_session *session, const char *key, const char *value);
const char *cork_session_get_metadata(const cork_session *session, const char *key);
cork_status cork_session_query(cork_session *session, const char *query, cork_message *result);
bool cork_session_is_active(const cork_session *session);
cork_status cork_session_flush(cork_session *session);
cork_status cork_session_reset(cork_session *session);
cork_transaction *cork_session_current_transaction(const cork_session *session);
cork_status cork_session_savepoint(cork_session *session, const char *name);
cork_status cork_session_rollback_to_savepoint(cork_session *session, const char *name);

#ifdef __cplusplus
}
#endif

#endif
cork_status cork_session_get_resource(const cork_session *session, cork_resource_id rid, cork_resource **out);



/* end of session.h */
