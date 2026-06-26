#include "cork/session.h"
#include <stdlib.h>
#include <string.h>

cork_status cork_session_create(cork_session **out, cork_session_id sid) {
    cork_session *session = (cork_session *)calloc(1, sizeof(cork_session));
    if (!session) return CORK_ERR_NOMEM;

    session->session_id = sid;
    session->resources = NULL;
    session->resource_ids = NULL;
    session->resource_count = 0;
    session->resource_capacity = 0;
    session->transaction = NULL;
    session->pending_message = NULL;
    session->ref_count = 1;
    session->destroyed = false;

    *out = session;
    return CORK_OK;
}

static void cork_session_free_resources(cork_session *session) {
    for (uint32_t i = 0; i < session->resource_count; i++) {
        if (session->resources[i]) {
            cork_resource_release(session->resources[i]);
            session->resources[i] = NULL;
        }
    }
    session->resource_count = 0;
}

void cork_session_destroy(cork_session *session) {
    if (!session) return;

    session->destroyed = true;

    if (session->transaction) {
        if (session->transaction->active) {
            cork_session_rollback_transaction(session);
        }
        free(session->transaction->resource_ids);
        free(session->transaction->resources);
        free(session->transaction->old_resource_ids);
        free(session->transaction->old_resources);
        free(session->transaction);
        session->transaction = NULL;
    }

    cork_session_free_resources(session);

    free(session->resources);
    free(session->resource_ids);
    free(session);
}

cork_status cork_session_add_resource(cork_session *session, cork_resource *res, cork_resource_id rid) {
    if (session->destroyed) return CORK_ERR_SESSION;

    if (session->resource_count >= session->resource_capacity) {
        uint32_t new_cap = session->resource_capacity ? session->resource_capacity * 2 : 16;
        cork_resource **new_res = (cork_resource **)realloc(session->resources, new_cap * sizeof(cork_resource *));
        cork_resource_id *new_ids = (cork_resource_id *)realloc(session->resource_ids, new_cap * sizeof(cork_resource_id));
        if (!new_res || !new_ids) {
            free(new_res);
            free(new_ids);
            return CORK_ERR_NOMEM;
        }
        session->resources = new_res;
        session->resource_ids = new_ids;
        session->resource_capacity = new_cap;
    }

    session->resources[session->resource_count] = res;
    session->resource_ids[session->resource_count] = rid;
    res->resource_id = rid;
    res->owner_id = session->session_id;
    cork_resource_retain(res);
    session->resource_count++;

    return CORK_OK;
}

cork_status cork_session_remove_resource(cork_session *session, cork_resource_id rid) {
    for (uint32_t i = 0; i < session->resource_count; i++) {
        if (session->resource_ids[i] == rid) {
            cork_resource_release(session->resources[i]);
            session->resources[i] = session->resources[session->resource_count - 1];
            session->resource_ids[i] = session->resource_ids[session->resource_count - 1];
            session->resource_count--;
            return CORK_OK;
        }
    }
    return CORK_ERR_NOT_FOUND;
}

cork_resource *cork_session_lookup_resource(const cork_session *session, cork_resource_id rid) {
    for (uint32_t i = 0; i < session->resource_count; i++) {
        if (session->resource_ids[i] == rid) {
            return session->resources[i];
        }
    }
    return NULL;
}

cork_status cork_session_transfer_resource(cork_session *from, cork_session *to, cork_resource_id rid) {
    cork_resource *res = cork_session_lookup_resource(from, rid);
    if (!res) return CORK_ERR_NOT_FOUND;

    cork_status status = cork_session_add_resource(to, res, rid);
    if (status != CORK_OK) return status;

    res->shared = true;
    return CORK_OK;
}

cork_status cork_session_begin_transaction(cork_session *session, uint32_t trans_id) {
    if (session->destroyed) return CORK_ERR_SESSION;
    if (session->transaction && session->transaction->active) return CORK_ERR_STATE;

    if (!session->transaction) {
        session->transaction = (cork_transaction *)calloc(1, sizeof(cork_transaction));
        if (!session->transaction) return CORK_ERR_NOMEM;
    }

    session->transaction->trans_id = trans_id;
    session->transaction->resource_count = 0;
    session->transaction->old_count = 0;
    session->transaction->active = true;
    session->transaction->committed = false;

    return CORK_OK;
}

cork_status cork_session_commit_transaction(cork_session *session) {
    if (!session->transaction || !session->transaction->active) return CORK_ERR_STATE;

    for (uint32_t i = 0; i < session->transaction->old_count; i++) {
        cork_resource_release(session->transaction->old_resources[i]);
        session->transaction->old_resources[i] = NULL;
    }

    session->transaction->active = false;
    session->transaction->committed = true;
    session->transaction->resource_count = 0;

    return CORK_OK;
}

cork_status cork_session_rollback_transaction(cork_session *session) {
    if (!session->transaction || !session->transaction->active) return CORK_ERR_STATE;

    for (uint32_t i = 0; i < session->transaction->resource_count; i++) {
        cork_resource_id rid = session->transaction->resource_ids[i];
        for (uint32_t j = 0; j < session->resource_count; j++) {
            if (session->resource_ids[j] == rid) {
                cork_resource_release(session->resources[j]);
                session->resources[j] = session->resources[session->resource_count - 1];
                session->resource_ids[j] = session->resource_ids[session->resource_count - 1];
                session->resource_count--;
                break;
            }
        }
    }

    for (uint32_t i = 0; i < session->transaction->old_count; i++) {
        cork_resource_id rid = session->transaction->old_resource_ids[i];
        cork_status status = cork_session_add_resource(session, session->transaction->old_resources[i], rid);
        if (status != CORK_OK) return status;
    }

    session->transaction->active = false;
    session->transaction->resource_count = 0;
    session->transaction->old_count = 0;

    return CORK_OK;
}

cork_status cork_session_attach_message(cork_session *session, cork_message *msg) {
    if (session->destroyed) return CORK_ERR_SESSION;

    cork_message_retain(msg);
    if (session->pending_message) {
        cork_message_release(session->pending_message);
    }
    session->pending_message = msg;
    msg->session_id = session->session_id;

    return cork_message_resolve_resources(msg, (void *)session);
}

void cork_session_detach_message(cork_session *session) {
    if (session->pending_message) {
        cork_message_release(session->pending_message);
        session->pending_message = NULL;
    }
}

cork_status cork_session_serialize(const cork_session *session, cork_buffer *out) {
    cork_status status = cork_buffer_write_uint32(out, session->session_id);
    if (status != CORK_OK) return status;
    status = cork_buffer_write_uint32(out, session->resource_count);
    if (status != CORK_OK) return status;

    for (uint32_t i = 0; i < session->resource_count; i++) {
        cork_resource *res = session->resources[i];
        if (!res) continue;
        status = cork_buffer_write_uint32(out, res->resource_id);
        if (status != CORK_OK) return status;
        status = cork_resource_serialize(res, out);
        if (status != CORK_OK) return status;
    }

    return CORK_OK;
}

cork_status cork_session_deserialize(cork_session *session, cork_reader *rd) {
    uint32_t sid;
    cork_status status = cork_reader_read_fixed32(rd, &sid);
    if (status != CORK_OK) return status;
    session->session_id = sid;

    uint64_t count;
    status = cork_reader_read_varint(rd, &count);
    if (status != CORK_OK) return status;

    for (uint64_t i = 0; i < count; i++) {
        uint64_t rid;
        status = cork_reader_read_varint(rd, &rid);
        if (status != CORK_OK) return status;

        uint64_t res_type, res_size;
        uint64_t res_flags;
        status = cork_reader_read_varint(rd, &res_type);
        if (status != CORK_OK) return status;
        status = cork_reader_read_varint(rd, &res_size);
        if (status != CORK_OK) return status;
        status = cork_reader_read_varint(rd, &res_flags);
        if (status != CORK_OK) return status;

        cork_resource *res;
        status = cork_resource_create_empty(&res, (uint32_t)res_type, (uint32_t)res_size);
        if (status != CORK_OK) return status;
        res->flags = (uint32_t)res_flags;

        if (res_size > 0) {
            const void *data;
            status = cork_reader_read_bytes(rd, (uint32_t)res_size, &data);
            if (status != CORK_OK) {
                cork_resource_release(res);
                return status;
            }
            memcpy(res->data, data, (uint32_t)res_size);
        }

        status = cork_session_add_resource(session, res, (uint32_t)rid);
        if (status != CORK_OK) {
            cork_resource_release(res);
            return status;
        }
    }

    return CORK_OK;
}
