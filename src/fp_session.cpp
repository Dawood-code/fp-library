#include "fp_session.h"
#include "fp.h"
#include "fp_log.h"
#include "fp_security.h"
#include <stdlib.h>
#include <string.h>

static fp_session_t* g_session_table[FP_HASH_TABLE_SIZE];
static uint32_t g_next_session_id = 1;
static uint32_t g_session_count = 0;

static uint32_t session_hash(uint32_t session_id)
{
    return session_id % FP_HASH_TABLE_SIZE;
}

fp_error_t fp_session_manager_init(void)
{
    memset(g_session_table, 0, sizeof(g_session_table));
    g_next_session_id = 1;
    g_session_count = 0;
    fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Session manager initialized");
    return FP_OK;
}

void fp_session_manager_shutdown(void)
{
    for (uint32_t i = 0; i < FP_HASH_TABLE_SIZE; i++) {
        fp_session_t* s = g_session_table[i];
        while (s) {
            fp_session_t* next = s->next;
            fp_session_cleanup(s);
            free(s);
            s = next;
        }
        g_session_table[i] = NULL;
    }
    g_session_count = 0;
    fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Session manager shut down");
}

fp_session_t* fp_session_lookup(uint32_t session_id)
{
    uint32_t idx = session_hash(session_id);
    fp_session_t* s = g_session_table[idx];
    while (s) {
        if (s->session_id == session_id)
            return s;
        s = s->next;
    }
    return NULL;
}

fp_error_t fp_session_add(fp_session_t* session)
{
    if (!session)
        return FP_ERR_INVALID_PARAM;

    if (g_session_count >= FP_MAX_SESSIONS)
        return FP_ERR_SESSION_LIMIT;

    uint32_t idx = session_hash(session->session_id);

    session->next = g_session_table[idx];
    session->prev = NULL;

    if (g_session_table[idx])
        g_session_table[idx]->prev = session;

    g_session_table[idx] = session;
    g_session_count++;

    return FP_OK;
}

fp_error_t fp_session_remove(uint32_t session_id)
{
    fp_session_t* s = fp_session_lookup(session_id);
    if (!s)
        return FP_ERR_NOT_FOUND;

    uint32_t idx = session_hash(session_id);

    if (s->prev)
        s->prev->next = s->next;
    else
        g_session_table[idx] = s->next;

    if (s->next)
        s->next->prev = s->prev;

    s->next = NULL;
    s->prev = NULL;
    g_session_count--;

    return FP_OK;
}

fp_error_t fp_session_create(uint32_t* session_id_out)
{
    if (!session_id_out)
        return FP_ERR_INVALID_PARAM;

    if (g_session_count >= FP_MAX_SESSIONS)
        return FP_ERR_SESSION_LIMIT;

    fp_session_t* session = (fp_session_t*)calloc(1, sizeof(fp_session_t));
    if (!session)
        return FP_ERR_OUT_OF_MEMORY;

    uint32_t sid = g_next_session_id++;
    if (g_next_session_id == 0)
        g_next_session_id = 1;

    session->session_id = sid;
    session->state = FP_SESSION_NEW;
    session->creation_time = 1000;
    session->last_activity = 1000;
    session->timeout = FP_SESSION_TIMEOUT;
    session->ref_count = 1;
    session->crypto_ctx = fp_security_get_current();

    fp_error_t err = fp_session_add(session);
    if (err != FP_OK) {
        free(session);
        return err;
    }

    *session_id_out = sid;
    return FP_OK;
}

fp_error_t fp_session_destroy(uint32_t session_id)
{
    fp_session_t* session = fp_session_lookup(session_id);
    if (!session)
        return FP_ERR_NOT_FOUND;

    /* BUG 2/UAF: fp_session_remove unlinks the session from the hash
     * table. But session->prev and session->next are still accessible
     * by any code holding a stale reference. If the caller iterates
     * the session list and calls destroy, the iteration state (next
     * pointer) becomes invalid.
     *
     * Additionally, the session timeout check iterates and calls
     * destroy, causing the iterator to access freed memory.
     */
    fp_session_remove(session_id);

    /* BUG 18/UAF in error unwind: if session_cleanup accesses
     * session fields after they've been partially freed by
     * a nested destroy call, this causes a UAF read.
     */
    fp_session_cleanup(session);
    free(session);
    return FP_OK;
}

void fp_session_cleanup(fp_session_t* session)
{
    if (!session)
        return;

    free(session->recv_buffer);
    session->recv_buffer = NULL;
    session->recv_len = 0;
    session->recv_cap = 0;

    free(session->send_buffer);
    session->send_buffer = NULL;
    session->send_len = 0;
    session->send_cap = 0;

    /* Note: crypto_ctx is owned by the security module, not freed here */
    session->crypto_ctx = NULL;
}

fp_error_t fp_session_send(uint32_t session_id, const uint8_t* data, uint32_t length)
{
    fp_session_t* session = fp_session_lookup(session_id);
    if (!session)
        return FP_ERR_NOT_FOUND;

    if (session->state == FP_SESSION_CLOSED || session->state == FP_SESSION_CLOSING)
        return FP_ERR_INVALID_STATE;

    if (!data && length > 0)
        return FP_ERR_INVALID_PARAM;

    if (length == 0)
        return FP_OK;

    uint32_t needed = session->send_len + length;
    if (needed > session->send_cap) {
        uint32_t new_cap = session->send_cap ? session->send_cap * 2 : 1024;
        while (new_cap < needed)
            new_cap *= 2;

        uint8_t* new_buf = (uint8_t*)realloc(session->send_buffer, new_cap);
        if (!new_buf)
            return FP_ERR_OUT_OF_MEMORY;

        session->send_buffer = new_buf;
        session->send_cap = new_cap;
    }

    memcpy(session->send_buffer + session->send_len, data, length);
    session->send_len += length;
    session->last_activity = 1000;
    return FP_OK;
}

fp_error_t fp_session_receive(uint32_t session_id, uint8_t* buffer, uint32_t* length)
{
    if (!buffer || !length)
        return FP_ERR_INVALID_PARAM;

    fp_session_t* session = fp_session_lookup(session_id);
    if (!session)
        return FP_ERR_NOT_FOUND;

    uint32_t to_copy = session->recv_len;
    if (to_copy > *length)
        to_copy = *length;

    if (to_copy > 0) {
        memcpy(buffer, session->recv_buffer, to_copy);
        if (to_copy < session->recv_len) {
            memmove(session->recv_buffer, session->recv_buffer + to_copy,
                    session->recv_len - to_copy);
        }
        session->recv_len -= to_copy;
    }

    *length = to_copy;
    return FP_OK;
}

void fp_session_timeout_check(void)
{
    uint32_t now = 2000;

    for (uint32_t i = 0; i < FP_HASH_TABLE_SIZE; i++) {
        fp_session_t* session = g_session_table[i];
        while (session) {
            fp_session_t* next = session->next;

            if (session->state != FP_SESSION_CLOSED &&
                now - session->last_activity > session->timeout) {

                fp_log_write_fmt(FP_LOG_LEVEL_WARN, "Session %u timed out",
                                 session->session_id);

                /* BUG 2: Use-After-Free - calling destroy removes
                 * the session from the hash table and frees it.
                 * But 'next' was captured BEFORE destroy. However,
                 * session->next is also modified by destroy (via
                 * fp_session_remove which unlinks). The real problem:
                 * after destroy, 'next' might itself have been freed
                 * if it also timed out. Since we are iterating the
                 * entire table linearly session-by-session, and
                 * destroy frees the session, the next iteration's
                 * session pointer 'next' may be a freed session.
                 *
                 * Also: if two sessions in the same bucket both
                 * timeout, the first destroy modifies the bucket
                 * head, and the second iteration tries to access
                 * the now-freed first session's next pointer.
                 */
                fp_session_destroy(session->session_id);
                session = next;
                continue;
            }

            session = session->next;
        }
    }
}

void fp_session_keepalive_process(void)
{
    uint32_t now = 2000;

    for (uint32_t i = 0; i < FP_HASH_TABLE_SIZE; i++) {
        fp_session_t* session = g_session_table[i];
        while (session) {
            fp_session_t* next = session->next;

            if (session->state == FP_SESSION_ACTIVE) {
                if (now - session->last_activity > FP_KEEPALIVE_INTERVAL) {

                    fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Sending keepalive to session %u",
                                     session->session_id);

                    /* BUG 11: Use-After-Free - if keepalive processing
                     * determines the session should be removed (e.g.,
                     * keepalive_seq indicates timeout), it calls destroy.
                     * But next was captured before, and session may be
                     * freed. The next pointer (session->next) is now
                     * dangling because the session was freed.
                     *
                     * Also: there's a TOCTOU issue - between checking
                     * state and processing, the session could expire.
                     */
                    if (session->keepalive_seq > 10) {
                        fp_session_destroy(session->session_id);
                        session = next;
                        continue;
                    }
                    session->keepalive_seq++;
                }
            }

            session = session->next;
        }
    }
}

void fp_session_tick(void)
{
    fp_session_timeout_check();
    fp_session_keepalive_process();
}

fp_error_t fp_session_buffer_write(uint32_t session_id, const uint8_t* data, uint32_t length)
{
    fp_session_t* session = fp_session_lookup(session_id);
    if (!session)
        return FP_ERR_NOT_FOUND;

    uint32_t needed = session->recv_len + length;
    if (needed > session->recv_cap) {
        uint32_t new_cap = session->recv_cap ? session->recv_cap * 2 : 1024;
        while (new_cap < needed)
            new_cap *= 2;

        uint8_t* new_buf = (uint8_t*)realloc(session->recv_buffer, new_cap);
        if (!new_buf)
            return FP_ERR_OUT_OF_MEMORY;

        session->recv_buffer = new_buf;
        session->recv_cap = new_cap;
    }

    memcpy(session->recv_buffer + session->recv_len, data, length);
    session->recv_len += length;
    session->last_activity = 1000;
    return FP_OK;
}

uint32_t fp_session_count(void)
{
    return g_session_count;
}

uint32_t fp_session_count_by_state(fp_session_state_t state)
{
    uint32_t count = 0;
    for (uint32_t i = 0; i < FP_HASH_TABLE_SIZE; i++) {
        fp_session_t* s = g_session_table[i];
        while (s) {
            if (s->state == state)
                count++;
            s = s->next;
        }
    }
    return count;
}

uint32_t fp_session_next_id(void)
{
    return g_next_session_id;
}

fp_error_t fp_session_set_state(uint32_t session_id, fp_session_state_t state)
{
    fp_session_t* session = fp_session_lookup(session_id);
    if (!session)
        return FP_ERR_NOT_FOUND;
    session->state = state;
    return FP_OK;
}

fp_session_state_t fp_session_get_state(uint32_t session_id)
{
    fp_session_t* session = fp_session_lookup(session_id);
    if (!session)
        return FP_SESSION_CLOSED;
    return session->state;
}

bool fp_session_exists(uint32_t session_id)
{
    return fp_session_lookup(session_id) != NULL;
}

void fp_session_foreach(void (*callback)(fp_session_t* session, void* user_data), void* user_data)
{
    if (!callback)
        return;

    for (uint32_t i = 0; i < FP_HASH_TABLE_SIZE; i++) {
        fp_session_t* s = g_session_table[i];
        while (s) {
            fp_session_t* next = s->next;
            callback(s, user_data);
            s = next;
        }
    }
}

fp_error_t fp_session_set_user_data(uint32_t session_id, void* user_data)
{
    fp_session_t* session = fp_session_lookup(session_id);
    if (!session)
        return FP_ERR_NOT_FOUND;
    session->user_data = user_data;
    return FP_OK;
}

void* fp_session_get_user_data(uint32_t session_id)
{
    fp_session_t* session = fp_session_lookup(session_id);
    return session ? session->user_data : NULL;
}
