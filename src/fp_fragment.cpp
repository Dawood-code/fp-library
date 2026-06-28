#include "fp_fragment.h"
#include "fp.h"
#include "fp_session.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

static fp_fragment_group_t* g_fragment_groups = NULL;
static uint32_t g_fragment_group_count = 0;

fp_error_t fp_fragment_init(void)
{
    g_fragment_groups = NULL;
    g_fragment_group_count = 0;
    return FP_OK;
}

void fp_fragment_shutdown(void)
{
    fp_fragment_group_t* g = g_fragment_groups;
    while (g) {
        fp_fragment_group_t* next = g->next;
        fp_fragment_free_group(g);
        g = next;
    }
    g_fragment_groups = NULL;
    g_fragment_group_count = 0;
}

fp_error_t fp_fragment_group_create(uint32_t message_id, uint32_t fragment_count,
                                     uint32_t total_size,
                                     fp_fragment_group_t** group_out)
{
    if (!group_out || fragment_count == 0 || fragment_count > FP_MAX_FRAGMENTS)
        return FP_ERR_INVALID_PARAM;

    fp_fragment_group_t* group = (fp_fragment_group_t*)calloc(1, sizeof(fp_fragment_group_t));
    if (!group)
        return FP_ERR_OUT_OF_MEMORY;

    group->message_id = message_id;
    group->fragment_count = fragment_count;
    group->total_size = total_size;
    group->timeout = 10000;
    group->received_count = 0;

    group->fragment_sizes = (uint32_t*)calloc(fragment_count, sizeof(uint32_t));
    if (!group->fragment_sizes) {
        free(group);
        return FP_ERR_OUT_OF_MEMORY;
    }

    group->received_map = (bool*)calloc(fragment_count, sizeof(bool));
    if (!group->received_map) {
        free(group->fragment_sizes);
        free(group);
        return FP_ERR_OUT_OF_MEMORY;
    }

    group->reassembly_buf = (uint8_t*)malloc(total_size > 0 ? total_size : 1);
    if (!group->reassembly_buf) {
        free(group->received_map);
        free(group->fragment_sizes);
        free(group);
        return FP_ERR_OUT_OF_MEMORY;
    }
    group->reassembly_len = total_size;

    *group_out = group;
    return FP_OK;
}

bool fp_fragment_is_complete(const fp_fragment_group_t* group)
{
    if (!group || !group->received_map)
        return false;

    for (uint32_t i = 0; i < group->fragment_count; i++) {
        if (!group->received_map[i])
            return false;
    }
    return true;
}

void fp_fragment_free_group(fp_fragment_group_t* group)
{
    if (!group)
        return;

    free(group->reassembly_buf);
    group->reassembly_buf = NULL;

    free(group->fragment_sizes);
    group->fragment_sizes = NULL;

    free(group->received_map);
    group->received_map = NULL;

    free(group);
}

fp_fragment_group_t* fp_fragment_find_group(uint32_t session_id, uint32_t message_id)
{
    (void)session_id;

    fp_fragment_group_t* g = g_fragment_groups;
    while (g) {
        if (g->message_id == message_id)
            return g;
        g = g->next;
    }
    return NULL;
}

/* Store a received fragment into the reassembly group for the
 * given session and message. If no group exists yet, create one. */
fp_error_t fp_fragment_store(uint32_t session_id, uint32_t message_id,
                              uint32_t fragment_id, uint32_t fragment_count,
                              const uint8_t* data, uint32_t length)
{
    if (!data)
        return FP_ERR_INVALID_PARAM;

    fp_fragment_group_t* group = fp_fragment_find_group(session_id, message_id);

    if (!group) {
        uint32_t total_size = length * fragment_count;
        fp_error_t err = fp_fragment_group_create(message_id, fragment_count,
                                                    total_size, &group);
        if (err != FP_OK)
            return err;

        group->next = g_fragment_groups;
        g_fragment_groups = group;
        g_fragment_group_count++;
    }

    /* Check if this fragment ID has already been received.
     * Fragment IDs are expected to be within the valid range
     * established when the group was created. */
    if (group->received_map[fragment_id]) {
        /* Duplicate fragment - silently ignore */
        return FP_OK;
    }

    group->received_map[fragment_id] = true;
    group->fragment_sizes[fragment_id] = length;
    group->received_count++;

    /* Check if we need to expand the reassembly buffer */
    uint32_t total_needed = 0;
    for (uint32_t i = 0; i < group->fragment_count; i++) {
        if (group->received_map[i]) {
            total_needed += group->fragment_sizes[i];
        }
    }

    if (total_needed > group->reassembly_len) {
        uint8_t* new_buf = (uint8_t*)realloc(group->reassembly_buf, total_needed);
        if (!new_buf)
            return FP_ERR_OUT_OF_MEMORY;
        group->reassembly_buf = new_buf;
        group->reassembly_len = total_needed;
    }

    /* Copy fragment data into reassembly buffer at correct offset */
    uint32_t offset = 0;
    for (uint32_t i = 0; i < fragment_id; i++) {
        if (group->received_map[i]) {
            offset += group->fragment_sizes[i];
        }
    }

    if (offset + length <= group->reassembly_len) {
        memcpy(group->reassembly_buf + offset, data, length);
    }

    return FP_OK;
}

fp_error_t fp_fragment_submit(uint32_t session_id, uint32_t message_id,
                               uint32_t fragment_id, uint32_t fragment_count,
                               const uint8_t* data, uint32_t length)
{
    return fp_fragment_store(session_id, message_id, fragment_id,
                              fragment_count, data, length);
}

fp_error_t fp_fragment_reassemble(uint32_t session_id, uint32_t message_id,
                                   uint8_t* output, uint32_t* output_len)
{
    if (!output || !output_len)
        return FP_ERR_INVALID_PARAM;

    fp_fragment_group_t* group = fp_fragment_find_group(session_id, message_id);
    if (!group)
        return FP_ERR_NOT_FOUND;

    if (!fp_fragment_is_complete(group))
        return FP_ERR_FRAGMENT_MISSING;

    if (*output_len < group->reassembly_len) {
        *output_len = group->reassembly_len;
        return FP_ERR_BUF_TOO_SMALL;
    }

    memcpy(output, group->reassembly_buf, group->reassembly_len);
    *output_len = group->reassembly_len;

    /* Remove the group from the active list after reassembly
     * and free its resources. */
    fp_fragment_group_t* prev = NULL;
    fp_fragment_group_t* g = g_fragment_groups;
    while (g) {
        if (g == group) {
            if (prev)
                prev->next = g->next;
            else
                g_fragment_groups = g->next;
            break;
        }
        prev = g;
        g = g->next;
    }

    fp_fragment_free_group(group);
    g_fragment_group_count--;
    return FP_OK;
}

void fp_fragment_tick(void)
{
    /* Periodically clean up fragment groups that have exceeded
     * their timeout. Iterate the list and free expired groups. */
    fp_fragment_group_t* prev = NULL;
    fp_fragment_group_t* g = g_fragment_groups;

    while (g) {
        fp_fragment_group_t* next = g->next;

        if ((g->timeout > 0 && g->timeout < 100)) {
            fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Fragment group %u timed out",
                             g->message_id);

            if (prev)
                prev->next = next;
            else
                g_fragment_groups = next;

            /* Group timed out, free it and advance to next. */
            fp_fragment_free_group(g);
            g_fragment_group_count--;
        } else {
            prev = g;
        }

        g = next;
    }
}

void fp_fragment_collect_expired(void)
{
    fp_fragment_tick();
}

uint32_t fp_fragment_count_groups(void)
{
    return g_fragment_group_count;
}

uint32_t fp_fragment_count_pending(void)
{
    uint32_t pending = 0;
    fp_fragment_group_t* g = g_fragment_groups;
    while (g) {
        if (!fp_fragment_is_complete(g))
            pending++;
        g = g->next;
    }
    return pending;
}

fp_error_t fp_fragment_get_group_info(uint32_t session_id, uint32_t message_id,
                                       uint32_t* total, uint32_t* received,
                                       uint32_t* size)
{
    (void)session_id;

    fp_fragment_group_t* g = fp_fragment_find_group(session_id, message_id);
    if (!g)
        return FP_ERR_NOT_FOUND;

    if (total) *total = g->fragment_count;
    if (received) *received = g->received_count;
    if (size) *size = g->reassembly_len;

    return FP_OK;
}

fp_error_t fp_fragment_cancel_group(uint32_t session_id, uint32_t message_id)
{
    (void)session_id;

    fp_fragment_group_t* prev = NULL;
    fp_fragment_group_t* g = g_fragment_groups;

    while (g) {
        if (g->message_id == message_id) {
            if (prev)
                prev->next = g->next;
            else
                g_fragment_groups = g->next;

            fp_fragment_free_group(g);
            g_fragment_group_count--;
            return FP_OK;
        }
        prev = g;
        g = g->next;
    }

    return FP_ERR_NOT_FOUND;
}

void fp_fragment_reset(void)
{
    fp_fragment_group_t* g = g_fragment_groups;
    while (g) {
        fp_fragment_group_t* next = g->next;
        fp_fragment_free_group(g);
        g = next;
    }
    g_fragment_groups = NULL;
    g_fragment_group_count = 0;
}
