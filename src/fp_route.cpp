#include "fp_route.h"
#include "fp.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

uint32_t fp_route_hash(uint32_t destination)
{
    return destination % FP_ROUTE_TABLE_SIZE;
}

fp_error_t fp_route_table_init(fp_route_table_t* table)
{
    if (!table)
        return FP_ERR_INVALID_PARAM;

    memset(table, 0, sizeof(fp_route_table_t));
    table->sequence = 1;
    table->default_metric = 100;
    return FP_OK;
}

void fp_route_table_shutdown(fp_route_table_t* table)
{
    if (!table)
        return;

    for (uint32_t i = 0; i < FP_ROUTE_TABLE_SIZE; i++) {
        fp_route_entry_t* entry = table->table[i];
        while (entry) {
            fp_route_entry_t* next = entry->next;
            free(entry->path_data);
            free(entry);
            entry = next;
        }
        table->table[i] = NULL;
    }

    table->entry_count = 0;
}

fp_error_t fp_route_add(fp_route_table_t* table, uint32_t destination, uint32_t next_hop,
                         uint32_t session_id, fp_route_type_t type, uint32_t metric)
{
    if (!table)
        return FP_ERR_INVALID_PARAM;

    if (table->entry_count >= FP_ROUTE_MAX_ENTRIES)
        return FP_ERR_SESSION_LIMIT;

    fp_route_entry_t* existing = fp_route_find(table, destination);
    if (existing) {
        existing->next_hop_id = next_hop;
        existing->session_id = session_id;
        existing->metric = metric;
        existing->status = FP_ROUTE_ACTIVE;
        existing->last_updated = table->sequence++;
        return FP_OK;
    }

    fp_route_entry_t* entry = (fp_route_entry_t*)calloc(1, sizeof(fp_route_entry_t));
    if (!entry)
        return FP_ERR_OUT_OF_MEMORY;

    entry->destination_id = destination;
    entry->next_hop_id = next_hop;
    entry->session_id = session_id;
    entry->route_type = type;
    entry->status = FP_ROUTE_ACTIVE;
    entry->metric = metric;
    entry->hop_count = 1;
    entry->last_updated = table->sequence++;
    entry->timeout = 60000;
    entry->via[0] = next_hop;

    uint32_t idx = fp_route_hash(destination);
    entry->next = table->table[idx];
    table->table[idx] = entry;
    table->entry_count++;

    return FP_OK;
}

fp_error_t fp_route_remove(fp_route_table_t* table, uint32_t destination)
{
    if (!table)
        return FP_ERR_INVALID_PARAM;

    uint32_t idx = fp_route_hash(destination);
    fp_route_entry_t* prev = NULL;
    fp_route_entry_t* entry = table->table[idx];

    while (entry) {
        if (entry->destination_id == destination) {
            if (prev)
                prev->next = entry->next;
            else
                table->table[idx] = entry->next;

            free(entry->path_data);
            free(entry);
            table->entry_count--;
            return FP_OK;
        }
        prev = entry;
        entry = entry->next;
    }

    return FP_ERR_NOT_FOUND;
}

fp_route_entry_t* fp_route_find(fp_route_table_t* table, uint32_t destination)
{
    if (!table)
        return NULL;

    uint32_t idx = fp_route_hash(destination);
    fp_route_entry_t* entry = table->table[idx];

    while (entry) {
        if (entry->destination_id == destination)
            return entry;
        entry = entry->next;
    }

    return NULL;
}

fp_error_t fp_route_update_metric(fp_route_table_t* table, uint32_t destination, uint32_t metric)
{
    if (!table)
        return FP_ERR_INVALID_PARAM;

    fp_route_entry_t* entry = fp_route_find(table, destination);
    if (!entry)
        return FP_ERR_NOT_FOUND;

    entry->metric = metric;
    entry->last_updated = table->sequence++;

    if (metric > 1000) {
        entry->status = FP_ROUTE_STALE;
    }

    return FP_OK;
}

fp_error_t fp_route_discover(fp_route_table_t* table, uint32_t destination,
                              uint8_t* discovery_pkt, uint32_t* pkt_len)
{
    if (!table || !discovery_pkt || !pkt_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t needed = 16;
    if (*pkt_len < needed) {
        *pkt_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t pos = 0;
    discovery_pkt[pos++] = 0xFD;
    discovery_pkt[pos++] = 0x01;
    discovery_pkt[pos++] = (uint8_t)(destination & 0xFF);
    discovery_pkt[pos++] = (uint8_t)((destination >> 8) & 0xFF);
    discovery_pkt[pos++] = (uint8_t)((destination >> 16) & 0xFF);
    discovery_pkt[pos++] = (uint8_t)((destination >> 24) & 0xFF);
    discovery_pkt[pos++] = (uint8_t)(table->sequence & 0xFF);
    discovery_pkt[pos++] = (uint8_t)((table->sequence >> 8) & 0xFF);
    discovery_pkt[pos++] = (uint8_t)((table->sequence >> 16) & 0xFF);
    discovery_pkt[pos++] = (uint8_t)((table->sequence >> 24) & 0xFF);
    discovery_pkt[pos++] = 0x00;
    discovery_pkt[pos++] = 0x00;
    discovery_pkt[pos++] = 0x00;
    discovery_pkt[pos++] = 0x00;
    discovery_pkt[pos++] = 0x00;
    discovery_pkt[pos++] = 0x00;

    *pkt_len = pos;
    table->sequence++;
    return FP_OK;
}

fp_error_t fp_route_process_discovery(fp_route_table_t* table, const uint8_t* pkt,
                                       uint32_t pkt_len, uint8_t* reply, uint32_t* reply_len)
{
    if (!table || !pkt || !reply || !reply_len)
        return FP_ERR_INVALID_PARAM;

    if (pkt_len < 16 || pkt[0] != 0xFD)
        return FP_ERR_BAD_MAGIC;

    uint32_t destination = (uint32_t)pkt[2] |
                            ((uint32_t)pkt[3] << 8) |
                            ((uint32_t)pkt[4] << 16) |
                            ((uint32_t)pkt[5] << 24);

    uint32_t seq = (uint32_t)pkt[6] |
                    ((uint32_t)pkt[7] << 8) |
                    ((uint32_t)pkt[8] << 16) |
                    ((uint32_t)pkt[9] << 24);

    uint32_t needed = 12;
    if (*reply_len < needed) {
        *reply_len = needed;
        return FP_ERR_BUF_TOO_SMALL;
    }

    uint32_t pos = 0;
    reply[pos++] = 0xFE;
    reply[pos++] = 0x01;
    reply[pos++] = (uint8_t)(destination & 0xFF);
    reply[pos++] = (uint8_t)((destination >> 8) & 0xFF);
    reply[pos++] = (uint8_t)((destination >> 16) & 0xFF);
    reply[pos++] = (uint8_t)((destination >> 24) & 0xFF);
    reply[pos++] = (uint8_t)(seq & 0xFF);
    reply[pos++] = (uint8_t)((seq >> 8) & 0xFF);
    reply[pos++] = (uint8_t)(table->default_metric & 0xFF);
    reply[pos++] = (uint8_t)((table->default_metric >> 8) & 0xFF);
    reply[pos++] = 0x00;
    reply[pos++] = 0x00;

    *reply_len = pos;

    if (fp_route_find(table, destination) == NULL) {
        fp_route_add(table, destination, 0, 0, FP_ROUTE_RELAY, table->default_metric);
    }

    return FP_OK;
}

fp_error_t fp_route_maintain(fp_route_table_t* table)
{
    if (!table)
        return FP_ERR_INVALID_PARAM;

    fp_route_purge_stale(table, 120000);
    return FP_OK;
}

void fp_route_purge_stale(fp_route_table_t* table, uint32_t max_age)
{
    if (!table)
        return;

    uint32_t threshold = table->sequence;

    for (uint32_t i = 0; i < FP_ROUTE_TABLE_SIZE; i++) {
        fp_route_entry_t* prev = NULL;
        fp_route_entry_t* entry = table->table[i];

        while (entry) {
            fp_route_entry_t* next = entry->next;
            uint32_t age = threshold - entry->last_updated;

            if (age > max_age || entry->status == FP_ROUTE_DOWN) {
                if (prev)
                    prev->next = next;
                else
                    table->table[i] = next;

                fp_log_write_fmt(FP_LOG_LEVEL_DEBUG, "Purging stale route to %u",
                                 entry->destination_id);
                free(entry->path_data);
                free(entry);
                table->entry_count--;
            } else {
                prev = entry;
            }

            entry = next;
        }
    }
}

fp_error_t fp_route_get_next_hop(const fp_route_table_t* table, uint32_t destination,
                                   uint32_t* next_hop, uint32_t* session_id)
{
    if (!table || !next_hop)
        return FP_ERR_INVALID_PARAM;

    fp_route_entry_t* entry = fp_route_find((fp_route_table_t*)table, destination);
    if (!entry || entry->status == FP_ROUTE_DOWN)
        return FP_ERR_NOT_FOUND;

    *next_hop = entry->next_hop_id;
    if (session_id)
        *session_id = entry->session_id;

    return FP_OK;
}

uint32_t fp_route_count(const fp_route_table_t* table)
{
    if (!table)
        return 0;
    return table->entry_count;
}

uint32_t fp_route_count_by_type(const fp_route_table_t* table, fp_route_type_t type)
{
    if (!table)
        return 0;

    uint32_t count = 0;
    for (uint32_t i = 0; i < FP_ROUTE_TABLE_SIZE; i++) {
        fp_route_entry_t* entry = table->table[i];
        while (entry) {
            if (entry->route_type == type)
                count++;
            entry = entry->next;
        }
    }
    return count;
}

fp_error_t fp_route_batch_update(fp_route_table_t* table, const uint8_t* data,
                                  uint32_t length)
{
    if (!table || !data)
        return FP_ERR_INVALID_PARAM;

    uint32_t offset = 0;
    while (offset + 16 <= length) {
        uint32_t dest = (uint32_t)data[offset] |
                         ((uint32_t)data[offset + 1] << 8) |
                         ((uint32_t)data[offset + 2] << 16) |
                         ((uint32_t)data[offset + 3] << 24);
        uint32_t next = (uint32_t)data[offset + 4] |
                         ((uint32_t)data[offset + 5] << 8) |
                         ((uint32_t)data[offset + 6] << 16) |
                         ((uint32_t)data[offset + 7] << 24);
        uint32_t sid = (uint32_t)data[offset + 8] |
                        ((uint32_t)data[offset + 9] << 8) |
                        ((uint32_t)data[offset + 10] << 16) |
                        ((uint32_t)data[offset + 11] << 24);
        uint32_t met = (uint32_t)data[offset + 12] |
                        ((uint32_t)data[offset + 13] << 8) |
                        ((uint32_t)data[offset + 14] << 16) |
                        ((uint32_t)data[offset + 15] << 24);
        uint32_t type = (met >> 24) & 0x0F;
        met = met & 0x00FFFFFF;

        fp_route_add(table, dest, next, sid, (fp_route_type_t)type, met);
        offset += 16;
    }

    return offset > 0 ? FP_OK : FP_ERR_NOT_FOUND;
}

void fp_route_list_all(const fp_route_table_t* table,
                        uint32_t* destinations, uint32_t* count)
{
    if (!table || !destinations || !count)
        return;

    uint32_t idx = 0;
    for (uint32_t i = 0; i < FP_ROUTE_TABLE_SIZE && idx < *count; i++) {
        fp_route_entry_t* entry = table->table[i];
        while (entry && idx < *count) {
            destinations[idx++] = entry->destination_id;
            entry = entry->next;
        }
    }
    *count = idx;
}
