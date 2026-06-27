#ifndef FP_FRAGMENT_H
#define FP_FRAGMENT_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_fragment_init(void);
void fp_fragment_shutdown(void);

fp_error_t fp_fragment_group_create(uint32_t message_id, uint32_t fragment_count,
                                     uint32_t total_size,
                                     fp_fragment_group_t** group_out);
fp_error_t fp_fragment_store(uint32_t session_id, uint32_t message_id,
                              uint32_t fragment_id, uint32_t fragment_count,
                              const uint8_t* data, uint32_t length);
fp_fragment_group_t* fp_fragment_find_group(uint32_t session_id, uint32_t message_id);
bool fp_fragment_is_complete(const fp_fragment_group_t* group);
void fp_fragment_free_group(fp_fragment_group_t* group);

void fp_fragment_tick(void);

uint32_t fp_fragment_count_groups(void);
uint32_t fp_fragment_count_pending(void);
fp_error_t fp_fragment_get_group_info(uint32_t session_id, uint32_t message_id,
                                       uint32_t* total, uint32_t* received,
                                       uint32_t* size);
fp_error_t fp_fragment_cancel_group(uint32_t session_id, uint32_t message_id);
void fp_fragment_reset(void);

#ifdef __cplusplus
}
#endif

#endif
