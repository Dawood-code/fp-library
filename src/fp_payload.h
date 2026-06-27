#ifndef FP_PAYLOAD_H
#define FP_PAYLOAD_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_payload_group_init(fp_payload_group_t* group, uint32_t capacity);
void fp_payload_group_free(fp_payload_group_t* group);

fp_error_t fp_payload_add(fp_payload_group_t* group, uint32_t id, uint32_t type,
                           const uint8_t* data, uint32_t length);
fp_error_t fp_payload_remove(fp_payload_group_t* group, uint32_t index);
fp_payload_entry_t* fp_payload_find(fp_payload_group_t* group, uint32_t id);

fp_error_t fp_payload_chain_append(fp_payload_entry_t* chain, fp_payload_entry_t* entry);
fp_error_t fp_payload_chain_process(fp_payload_entry_t* chain, uint32_t flags);
void fp_payload_chain_free(fp_payload_entry_t* chain);

bool fp_payload_validate_type(uint32_t type);
uint32_t fp_payload_calc_checksum(const fp_payload_entry_t* entry);

fp_error_t fp_payload_split(fp_payload_group_t* group, uint32_t index,
                             uint32_t split_offset, fp_payload_group_t* out_group);
fp_error_t fp_payload_merge(fp_payload_group_t* group, uint32_t index_a, uint32_t index_b);
uint32_t fp_payload_total_size(const fp_payload_group_t* group);
fp_error_t fp_payload_duplicate(const fp_payload_entry_t* entry, fp_payload_entry_t** out);
fp_error_t fp_payload_find_by_type(const fp_payload_group_t* group, uint32_t type,
                                    uint32_t* indices, uint32_t* count);
void fp_payload_sort_by_id(fp_payload_group_t* group);
void fp_payload_sort_by_type(fp_payload_group_t* group);

#ifdef __cplusplus
}
#endif

#endif
