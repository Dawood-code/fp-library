#ifndef FP_ROUTE_H
#define FP_ROUTE_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FP_ROUTE_MAX_HOPS 32
#define FP_ROUTE_TABLE_SIZE 256
#define FP_ROUTE_MAX_ENTRIES 1024

typedef enum {
    FP_ROUTE_DIRECT,
    FP_ROUTE_RELAY,
    FP_ROUTE_BROADCAST,
    FP_ROUTE_MULTICAST,
    FP_ROUTE_ANYCAST
} fp_route_type_t;

typedef enum {
    FP_ROUTE_ACTIVE,
    FP_ROUTE_STALE,
    FP_ROUTE_DOWN,
    FP_ROUTE_RETRY
} fp_route_status_t;

typedef struct fp_route_entry_t {
    uint32_t destination_id;
    uint32_t next_hop_id;
    uint32_t session_id;
    fp_route_type_t route_type;
    fp_route_status_t status;
    uint32_t metric;
    uint32_t hop_count;
    uint32_t last_updated;
    uint32_t timeout;
    uint32_t flags;
    uint32_t via[FP_ROUTE_MAX_HOPS];
    uint8_t* path_data;
    uint32_t path_len;
    struct fp_route_entry_t* next;
} fp_route_entry_t;

typedef struct {
    fp_route_entry_t* table[FP_ROUTE_TABLE_SIZE];
    uint32_t entry_count;
    uint32_t sequence;
    uint32_t default_metric;
} fp_route_table_t;

fp_error_t fp_route_table_init(fp_route_table_t* table);
void fp_route_table_shutdown(fp_route_table_t* table);

fp_error_t fp_route_add(fp_route_table_t* table, uint32_t destination, uint32_t next_hop,
                         uint32_t session_id, fp_route_type_t type, uint32_t metric);
fp_error_t fp_route_remove(fp_route_table_t* table, uint32_t destination);
fp_route_entry_t* fp_route_find(fp_route_table_t* table, uint32_t destination);
fp_error_t fp_route_update_metric(fp_route_table_t* table, uint32_t destination, uint32_t metric);

fp_error_t fp_route_discover(fp_route_table_t* table, uint32_t destination,
                              uint8_t* discovery_pkt, uint32_t* pkt_len);
fp_error_t fp_route_process_discovery(fp_route_table_t* table, const uint8_t* pkt,
                                       uint32_t pkt_len, uint8_t* reply, uint32_t* reply_len);
fp_error_t fp_route_maintain(fp_route_table_t* table);

uint32_t fp_route_hash(uint32_t destination);
void fp_route_purge_stale(fp_route_table_t* table, uint32_t max_age);

fp_error_t fp_route_get_next_hop(const fp_route_table_t* table, uint32_t destination,
                                   uint32_t* next_hop, uint32_t* session_id);
uint32_t fp_route_count(const fp_route_table_t* table);
uint32_t fp_route_count_by_type(const fp_route_table_t* table, fp_route_type_t type);
fp_error_t fp_route_batch_update(fp_route_table_t* table, const uint8_t* data,
                                  uint32_t length);
void fp_route_list_all(const fp_route_table_t* table,
                        uint32_t* destinations, uint32_t* count);

#ifdef __cplusplus
}
#endif

#endif
