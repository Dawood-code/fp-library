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

#ifdef __cplusplus
}
#endif

#endif
