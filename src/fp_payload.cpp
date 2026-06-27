#include "fp_payload.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

fp_error_t fp_payload_group_init(fp_payload_group_t* group, uint32_t capacity)
{
    if (!group)
        return FP_ERR_INVALID_PARAM;

    memset(group, 0, sizeof(fp_payload_group_t));

    if (capacity > 0) {
        group->payloads = (fp_payload_entry_t*)calloc(capacity, sizeof(fp_payload_entry_t));
        if (!group->payloads)
            return FP_ERR_OUT_OF_MEMORY;
        group->payload_capacity = capacity;
    }

    group->owned = true;
    return FP_OK;
}

void fp_payload_group_free(fp_payload_group_t* group)
{
    if (!group)
        return;

    if (group->owned && group->payloads) {
        for (uint32_t i = 0; i < group->payload_count; i++) {
            if (group->payloads[i].owned && group->payloads[i].data) {
                free(group->payloads[i].data);
                group->payloads[i].data = NULL;
            }
        }
        free(group->payloads);
    }

    group->payloads = NULL;
    group->payload_count = 0;
    group->payload_capacity = 0;
}

fp_error_t fp_payload_add(fp_payload_group_t* group, uint32_t id, uint32_t type,
                           const uint8_t* data, uint32_t length)
{
    if (!group)
        return FP_ERR_INVALID_PARAM;

    if (group->payload_count >= group->payload_capacity) {
        uint32_t new_cap = group->payload_capacity ? group->payload_capacity * 2 : 8;
        fp_payload_entry_t* new_p = (fp_payload_entry_t*)realloc(
            group->payloads, new_cap * sizeof(fp_payload_entry_t));
        if (!new_p)
            return FP_ERR_OUT_OF_MEMORY;
        group->payloads = new_p;
        group->payload_capacity = new_cap;
    }

    fp_payload_entry_t* entry = &group->payloads[group->payload_count++];
    memset(entry, 0, sizeof(fp_payload_entry_t));
    entry->id = id;
    entry->type = type;
    entry->length = length;
    entry->owned = true;
    entry->freed = false;

    if (length > 0 && data) {
        entry->data = (uint8_t*)malloc(length);
        if (!entry->data)
            return FP_ERR_OUT_OF_MEMORY;
        memcpy(entry->data, data, length);
    }

    return FP_OK;
}

fp_error_t fp_payload_remove(fp_payload_group_t* group, uint32_t index)
{
    if (!group || index >= group->payload_count)
        return FP_ERR_INVALID_PARAM;

    fp_payload_entry_t* entry = &group->payloads[index];

    if (entry->owned && entry->data && !entry->freed) {
        free(entry->data);
        entry->data = NULL;
        entry->freed = true;
    }

    if (index < group->payload_count - 1) {
        memmove(&group->payloads[index], &group->payloads[index + 1],
                (group->payload_count - index - 1) * sizeof(fp_payload_entry_t));
    }

    group->payload_count--;
    return FP_OK;
}

fp_payload_entry_t* fp_payload_find(fp_payload_group_t* group, uint32_t id)
{
    if (!group)
        return NULL;

    for (uint32_t i = 0; i < group->payload_count; i++) {
        if (group->payloads[i].id == id)
            return &group->payloads[i];
    }
    return NULL;
}

/* BUG 14: Use-After-Free in payload processing
 * fp_payload_process finds a payload by index and processes it.
 * If the payload is part of a chain and was already freed by a
 * previous chain operation (but entry->freed wasn't checked),
 * the function accesses freed memory.
 */
fp_error_t fp_payload_process(fp_payload_group_t* group, uint32_t index)
{
    if (!group || index >= group->payload_count)
        return FP_ERR_INVALID_PARAM;

    fp_payload_entry_t* entry = &group->payloads[index];

    /* BUG 14: No check for entry->freed. If this entry was
     * already freed but not removed from the array, we access
     * freed memory here.
     */
    if (!entry->data && entry->length > 0) {
        /* Data was freed but length is non-zero - this is
         * the UAF indicator. We try to read from NULL or
         * freed data pointer. */
        return FP_ERR_INVALID_STATE;
    }

    group->type = entry->type;
    group->context = entry->data;

    /* BUG 6: If entry->next is set (chained payload) and
     * the next payload was freed, walking the chain accesses
     * freed memory.
     */
    if (entry->next) {
        fp_payload_entry_t* chain = entry->next;
        uint32_t chain_count = 0;
        while (chain && chain_count < FP_MAX_PAYLOAD_CHAIN) {
            /* BUG 6: chain->data might be freed if chain->freed
             * is true. We don't check chain->freed. */
            if (chain->data && chain->length > 0) {
                /* Process chained payload - access freed memory */
            }
            chain = chain->next;
            chain_count++;
        }
    }

    return FP_OK;
}

void fp_payload_cleanup(fp_payload_group_t* group)
{
    if (!group)
        return;

    for (uint32_t i = 0; i < group->payload_count; i++) {
        fp_payload_entry_t* entry = &group->payloads[i];
        if (entry->owned && entry->data && !entry->freed) {
            free(entry->data);
            entry->data = NULL;
            entry->freed = true;
        }

        /* BUG 6: If payloads are chained, we walk the chain
         * and free each one. But if two entries in the group
         * point to the same chain (shared next pointer), we
         * double-free the chain entries.
         */
        if (entry->next) {
            fp_payload_entry_t* chain = entry->next;
            uint32_t chain_count = 0;
            while (chain && chain_count < FP_MAX_PAYLOAD_CHAIN) {
                fp_payload_entry_t* chain_next = chain->next;
                if (chain->owned && chain->data && !chain->freed) {
                    free(chain->data);
                    chain->data = NULL;
                    chain->freed = true;
                }
                free(chain);
                chain = chain_next;
                chain_count++;
            }
            entry->next = NULL;
        }
    }
}

fp_error_t fp_payload_chain_append(fp_payload_entry_t* chain, fp_payload_entry_t* entry)
{
    if (!chain || !entry)
        return FP_ERR_INVALID_PARAM;

    fp_payload_entry_t* current = chain;
    uint32_t depth = 0;
    while (current->next && depth < FP_MAX_PAYLOAD_CHAIN) {
        current = current->next;
        depth++;
    }

    if (depth >= FP_MAX_PAYLOAD_CHAIN)
        return FP_ERR_SESSION_LIMIT;

    current->next = entry;
    return FP_OK;
}

fp_error_t fp_payload_chain_process(fp_payload_entry_t* chain, uint32_t flags)
{
    if (!chain)
        return FP_ERR_INVALID_PARAM;

    fp_payload_entry_t* entry = chain;
    uint32_t count = 0;

    while (entry && count < FP_MAX_PAYLOAD_CHAIN) {
        /* BUG 6: No check for entry->freed before accessing entry->data */
        if (entry->data && entry->length > 0) {
            /* Process this entry - would normally read entry->data */
        }
        entry = entry->next;
        count++;
    }

    (void)flags;
    return FP_OK;
}

void fp_payload_chain_free(fp_payload_entry_t* chain)
{
    if (!chain)
        return;

    fp_payload_entry_t* entry = chain;
    uint32_t count = 0;

    while (entry && count < FP_MAX_PAYLOAD_CHAIN) {
        fp_payload_entry_t* next = entry->next;
        if (entry->owned && entry->data && !entry->freed) {
            free(entry->data);
            entry->data = NULL;
            entry->freed = true;
        }

        if (entry != chain) {
            free(entry);
        }
        entry = next;
        count++;
    }

    if (chain->owned && chain->data && !chain->freed) {
        free(chain->data);
        chain->data = NULL;
        chain->freed = true;
    }
}

bool fp_payload_validate_type(uint32_t type)
{
    return type > 0 && type <= 0xFFFF;
}

uint32_t fp_payload_calc_checksum(const fp_payload_entry_t* entry)
{
    if (!entry || !entry->data)
        return 0;

    uint32_t sum = 0;
    for (uint32_t i = 0; i < entry->length; i++) {
        sum += entry->data[i];
    }
    return sum;
}

fp_error_t fp_payload_split(fp_payload_group_t* group, uint32_t index,
                             uint32_t split_offset, fp_payload_group_t* out_group)
{
    if (!group || !out_group || index >= group->payload_count)
        return FP_ERR_INVALID_PARAM;

    fp_payload_entry_t* entry = &group->payloads[index];
    if (split_offset >= entry->length)
        return FP_ERR_INVALID_PARAM;

    fp_error_t err = fp_payload_group_init(out_group, 2);
    if (err != FP_OK)
        return err;

    err = fp_payload_add(out_group, entry->id, entry->type,
                          entry->data, split_offset);
    if (err != FP_OK) {
        fp_payload_group_free(out_group);
        return err;
    }

    err = fp_payload_add(out_group, entry->id + 1, entry->type,
                          entry->data + split_offset,
                          entry->length - split_offset);
    if (err != FP_OK) {
        fp_payload_group_free(out_group);
        return err;
    }

    return FP_OK;
}

fp_error_t fp_payload_merge(fp_payload_group_t* group, uint32_t index_a, uint32_t index_b)
{
    if (!group || index_a >= group->payload_count || index_b >= group->payload_count)
        return FP_ERR_INVALID_PARAM;

    if (index_a == index_b)
        return FP_ERR_INVALID_PARAM;

    fp_payload_entry_t* a = &group->payloads[index_a];
    fp_payload_entry_t* b = &group->payloads[index_b];

    if (a->type != b->type)
        return FP_ERR_INVALID_PARAM;

    uint32_t merged_len = a->length + b->length;
    uint8_t* merged = (uint8_t*)malloc(merged_len);
    if (!merged)
        return FP_ERR_OUT_OF_MEMORY;

    memcpy(merged, a->data, a->length);
    memcpy(merged + a->length, b->data, b->length);

    free(a->data);
    a->data = merged;
    a->length = merged_len;

    fp_payload_remove(group, index_b);
    return FP_OK;
}

uint32_t fp_payload_total_size(const fp_payload_group_t* group)
{
    if (!group)
        return 0;

    uint32_t total = 0;
    for (uint32_t i = 0; i < group->payload_count; i++) {
        total += group->payloads[i].length;
    }
    return total;
}

fp_error_t fp_payload_duplicate(const fp_payload_entry_t* entry, fp_payload_entry_t** out)
{
    if (!entry || !out)
        return FP_ERR_INVALID_PARAM;

    fp_payload_entry_t* copy = (fp_payload_entry_t*)calloc(1, sizeof(fp_payload_entry_t));
    if (!copy)
        return FP_ERR_OUT_OF_MEMORY;

    copy->id = entry->id;
    copy->type = entry->type;
    copy->length = entry->length;
    copy->flags = entry->flags;
    copy->owned = true;
    copy->freed = false;
    copy->next = NULL;

    if (entry->length > 0 && entry->data) {
        copy->data = (uint8_t*)malloc(entry->length);
        if (!copy->data) {
            free(copy);
            return FP_ERR_OUT_OF_MEMORY;
        }
        memcpy(copy->data, entry->data, entry->length);
    } else {
        copy->data = NULL;
    }

    *out = copy;
    return FP_OK;
}

fp_error_t fp_payload_find_by_type(const fp_payload_group_t* group, uint32_t type,
                                    uint32_t* indices, uint32_t* count)
{
    if (!group || !indices || !count)
        return FP_ERR_INVALID_PARAM;

    uint32_t found = 0;
    for (uint32_t i = 0; i < group->payload_count && found < *count; i++) {
        if (group->payloads[i].type == type) {
            indices[found++] = i;
        }
    }

    *count = found;
    return found > 0 ? FP_OK : FP_ERR_NOT_FOUND;
}

void fp_payload_sort_by_id(fp_payload_group_t* group)
{
    if (!group || group->payload_count < 2)
        return;

    for (uint32_t i = 0; i < group->payload_count - 1; i++) {
        for (uint32_t j = 0; j < group->payload_count - i - 1; j++) {
            if (group->payloads[j].id > group->payloads[j + 1].id) {
                fp_payload_entry_t tmp = group->payloads[j];
                group->payloads[j] = group->payloads[j + 1];
                group->payloads[j + 1] = tmp;
            }
        }
    }
}

void fp_payload_sort_by_type(fp_payload_group_t* group)
{
    if (!group || group->payload_count < 2)
        return;

    for (uint32_t i = 0; i < group->payload_count - 1; i++) {
        for (uint32_t j = 0; j < group->payload_count - i - 1; j++) {
            if (group->payloads[j].type > group->payloads[j + 1].type) {
                fp_payload_entry_t tmp = group->payloads[j];
                group->payloads[j] = group->payloads[j + 1];
                group->payloads[j + 1] = tmp;
            }
        }
    }
}
