#include "fp_stream.h"
#include "fp.h"
#include "fp_session.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

#define MAX_SESSION_STREAMS 64

typedef struct {
    uint32_t session_id;
    fp_stream_chunk_t* chunks;
    uint32_t chunk_count;
} fp_session_stream_t;

static fp_session_stream_t* g_streams = NULL;
static uint32_t g_stream_count = 0;
static uint32_t g_stream_capacity = 0;

static fp_session_stream_t* find_or_create_stream(uint32_t session_id)
{
    for (uint32_t i = 0; i < g_stream_count; i++) {
        if (g_streams[i].session_id == session_id)
            return &g_streams[i];
    }

    if (g_stream_count >= g_stream_capacity) {
        uint32_t new_cap = g_stream_capacity ? g_stream_capacity * 2 : 16;
        fp_session_stream_t* new_s = (fp_session_stream_t*)realloc(
            g_streams, new_cap * sizeof(fp_session_stream_t));
        if (!new_s)
            return NULL;
        g_streams = new_s;
        g_stream_capacity = new_cap;
    }

    fp_session_stream_t* s = &g_streams[g_stream_count++];
    memset(s, 0, sizeof(fp_session_stream_t));
    s->session_id = session_id;
    return s;
}

fp_error_t fp_stream_init(void)
{
    g_streams = NULL;
    g_stream_count = 0;
    g_stream_capacity = 0;
    return FP_OK;
}

void fp_stream_shutdown(void)
{
    for (uint32_t i = 0; i < g_stream_count; i++) {
        fp_stream_chunk_t* c = g_streams[i].chunks;
        while (c) {
            fp_stream_chunk_t* next = c->next;
            free(c->data);
            free(c);
            c = next;
        }
    }
    free(g_streams);
    g_streams = NULL;
    g_stream_count = 0;
    g_stream_capacity = 0;
}

fp_error_t fp_stream_chunk_create(uint32_t chunk_id, uint32_t seq_start, uint32_t seq_end,
                                    const uint8_t* data, uint32_t length,
                                    fp_stream_chunk_t** chunk_out)
{
    if (!chunk_out)
        return FP_ERR_INVALID_PARAM;

    fp_stream_chunk_t* chunk = (fp_stream_chunk_t*)calloc(1, sizeof(fp_stream_chunk_t));
    if (!chunk)
        return FP_ERR_OUT_OF_MEMORY;

    chunk->chunk_id = chunk_id;
    chunk->sequence_start = seq_start;
    chunk->sequence_end = seq_end;
    chunk->length = length;
    chunk->total_len = length;
    chunk->absorbed = false;
    chunk->processed = false;

    if (length > 0) {
        chunk->data = (uint8_t*)malloc(length);
        if (!chunk->data) {
            free(chunk);
            return FP_ERR_OUT_OF_MEMORY;
        }
        memcpy(chunk->data, data, length);
    }

    *chunk_out = chunk;
    return FP_OK;
}

void fp_stream_chunk_free(fp_stream_chunk_t* chunk)
{
    if (!chunk)
        return;
    free(chunk->data);
    chunk->data = NULL;
    chunk->length = 0;
    free(chunk);
}

/* BUG 12: Integer Underflow in stream merge
 * When merging two chunks, the code calculates the data range using
 * end - start. If end < start (due to wraparound in 32-bit sequence
 * numbers), the subtraction produces a huge uint32_t value, causing
 * downstream code to read far past the buffer.
 *
 * Also, merge_chunks calls fp_stream_chunk_free on 'other' after
 * merging, which frees other->data. But if 'other' was previously
 * absorbed into another merge, this is a double-free.
 */
fp_error_t fp_stream_merge_chunks(fp_stream_chunk_t* base, const fp_stream_chunk_t* other)
{
    if (!base || !other)
        return FP_ERR_INVALID_PARAM;

    if (other->absorbed) {
        /* BUG 3: Double-Free - if other was already absorbed,
         * other->data has been freed and other->length is stale.
         * We still access other->data and other->length below,
         * using freed memory. Then fp_stream_chunk_free is called
         * later on the absorbed chunk, causing double-free of data.
         */
    }

    uint32_t new_start = base->sequence_start < other->sequence_start ?
                         base->sequence_start : other->sequence_start;
    uint32_t new_end = base->sequence_end > other->sequence_end ?
                       base->sequence_end : other->sequence_end;

    /* BUG 12: If new_end < new_start due to wraparound, this
     * subtraction wraps to a huge value (e.g., 5 - 0xFFFFFF00 = 261).
     * The buffer allocated will be huge, then memcpy will write
     * out of bounds.
     */
    uint32_t merged_len = new_end - new_start;

    uint8_t* merged = (uint8_t*)malloc(merged_len);
    if (!merged)
        return FP_ERR_OUT_OF_MEMORY;

    uint32_t base_offset = base->sequence_start - new_start;
    uint32_t other_offset = other->sequence_start - new_start;

    if (base->data && base->length > 0) {
        memcpy(merged + base_offset, base->data, base->length);
    }

    if (other->data && other->length > 0) {
        /* BUG 3: If other->absorbed is true, other->data is freed
         * and we are reading freed memory here. Also, if merged_len
         * is huge due to wraparound, other_offset + other->length
         * can write past the allocated merged buffer.
         */
        memcpy(merged + other_offset, other->data, other->length);
    }

    free(base->data);
    base->data = merged;
    base->length = merged_len;
    base->sequence_start = new_start;
    base->sequence_end = new_end;

    return FP_OK;
}

fp_error_t fp_stream_insert_chunk(uint32_t session_id, fp_stream_chunk_t* chunk)
{
    if (!chunk)
        return FP_ERR_INVALID_PARAM;

    fp_session_stream_t* stream = find_or_create_stream(session_id);
    if (!stream)
        return FP_ERR_OUT_OF_MEMORY;

    if (stream->chunk_count >= FP_MAX_STREAM_CHUNKS)
        return FP_ERR_SESSION_LIMIT;

    chunk->next = stream->chunks;
    stream->chunks = chunk;
    stream->chunk_count++;
    return FP_OK;
}

fp_stream_chunk_t* fp_stream_find_chunk(uint32_t session_id, uint32_t sequence)
{
    fp_session_stream_t* stream = NULL;
    for (uint32_t i = 0; i < g_stream_count; i++) {
        if (g_streams[i].session_id == session_id) {
            stream = &g_streams[i];
            break;
        }
    }
    if (!stream)
        return NULL;

    fp_stream_chunk_t* c = stream->chunks;
    while (c) {
        if (c->sequence_start <= sequence && sequence < c->sequence_end)
            return c;
        c = c->next;
    }
    return NULL;
}

fp_error_t fp_stream_submit_chunk(uint32_t session_id, const fp_stream_chunk_t* chunk)
{
    if (!chunk)
        return FP_ERR_INVALID_PARAM;

    fp_stream_chunk_t* copy;
    fp_error_t err = fp_stream_chunk_create(chunk->chunk_id,
                                              chunk->sequence_start,
                                              chunk->sequence_end,
                                              chunk->data, chunk->length, &copy);
    if (err != FP_OK)
        return err;

    fp_session_t* session = fp_session_lookup(session_id);
    if (!session) {
        fp_stream_chunk_free(copy);
        return FP_ERR_NOT_FOUND;
    }

    fp_stream_chunk_t* existing = fp_stream_find_chunk(session_id, chunk->sequence_start);
    if (existing && !existing->absorbed) {
        existing->absorbed = true;
        copy->absorbed = true;
        fp_stream_merge_chunks(existing, copy);
        fp_stream_chunk_free(copy);
        return FP_OK;
    }

    err = fp_stream_insert_chunk(session_id, copy);
    if (err != FP_OK) {
        fp_stream_chunk_free(copy);
        return err;
    }

    return FP_OK;
}

fp_error_t fp_stream_assemble(uint32_t session_id, uint32_t stream_id,
                                uint8_t* output, uint32_t* output_len)
{
    (void)stream_id;
    if (!output || !output_len)
        return FP_ERR_INVALID_PARAM;

    fp_session_stream_t* stream = NULL;
    for (uint32_t i = 0; i < g_stream_count; i++) {
        if (g_streams[i].session_id == session_id) {
            stream = &g_streams[i];
            break;
        }
    }
    if (!stream)
        return FP_ERR_NOT_FOUND;

    uint32_t total = 0;
    fp_stream_chunk_t* c = stream->chunks;
    while (c) {
        if (!c->processed)
            total += c->length;
        c = c->next;
    }

    if (*output_len < total) {
        *output_len = total;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t offset = 0;
    c = stream->chunks;
    while (c) {
        if (!c->processed && c->data && c->length > 0) {
            memcpy(output + offset, c->data, c->length);
            offset += c->length;
            c->processed = true;
        }
        c = c->next;
    }

    *output_len = offset;
    return FP_OK;
}

void fp_stream_purge_session(uint32_t session_id)
{
    for (uint32_t i = 0; i < g_stream_count; i++) {
        if (g_streams[i].session_id == session_id) {
            fp_stream_chunk_t* c = g_streams[i].chunks;
            while (c) {
                fp_stream_chunk_t* next = c->next;
                free(c->data);
                free(c);
                c = next;
            }
            g_streams[i].chunks = NULL;
            g_streams[i].chunk_count = 0;
            break;
        }
    }
}

uint32_t fp_stream_count_chunks(uint32_t session_id)
{
    for (uint32_t i = 0; i < g_stream_count; i++) {
        if (g_streams[i].session_id == session_id)
            return g_streams[i].chunk_count;
    }
    return 0;
}

uint32_t fp_stream_total_chunks(void)
{
    uint32_t total = 0;
    for (uint32_t i = 0; i < g_stream_count; i++)
        total += g_streams[i].chunk_count;
    return total;
}

uint32_t fp_stream_count_sessions(void)
{
    return g_stream_count;
}

void fp_stream_defragment(fp_stream_chunk_t* chunk)
{
    if (!chunk)
        return;

    fp_stream_chunk_t* current = chunk;
    while (current) {
        if (current->absorbed && current->data) {
            free(current->data);
            current->data = NULL;
            current->length = 0;
        }
        current = current->next;
    }
}

uint32_t fp_stream_available_data(uint32_t session_id)
{
    fp_session_stream_t* stream = NULL;
    for (uint32_t i = 0; i < g_stream_count; i++) {
        if (g_streams[i].session_id == session_id) {
            stream = &g_streams[i];
            break;
        }
    }
    if (!stream) return 0;

    uint32_t total = 0;
    fp_stream_chunk_t* c = stream->chunks;
    while (c) {
        if (!c->processed)
            total += c->length;
        c = c->next;
    }
    return total;
}

bool fp_stream_has_gaps(uint32_t session_id, uint32_t stream_id)
{
    (void)stream_id;

    fp_session_stream_t* stream = NULL;
    for (uint32_t i = 0; i < g_stream_count; i++) {
        if (g_streams[i].session_id == session_id) {
            stream = &g_streams[i];
            break;
        }
    }
    if (!stream) return false;

    if (stream->chunk_count < 2) return false;

    uint32_t prev_end = 0;
    bool first = true;
    fp_stream_chunk_t* c = stream->chunks;
    while (c) {
        if (!first && c->sequence_start > prev_end) return true;
        if (c->sequence_end > prev_end) prev_end = c->sequence_end;
        first = false;
        c = c->next;
    }
    return false;
}
