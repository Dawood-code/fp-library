#ifndef FP_SESSION_H
#define FP_SESSION_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_session_manager_init(void);
void fp_session_manager_shutdown(void);

fp_session_t* fp_session_lookup(uint32_t session_id);
fp_error_t fp_session_add(fp_session_t* session);
fp_error_t fp_session_remove(uint32_t session_id);

void fp_session_timeout_check(void);
void fp_session_keepalive_process(void);

fp_error_t fp_session_buffer_write(uint32_t session_id, const uint8_t* data, uint32_t length);
void fp_session_cleanup(fp_session_t* session);

uint32_t fp_session_count(void);
uint32_t fp_session_count_by_state(fp_session_state_t state);
uint32_t fp_session_next_id(void);
fp_error_t fp_session_set_state(uint32_t session_id, fp_session_state_t state);
fp_session_state_t fp_session_get_state(uint32_t session_id);
bool fp_session_exists(uint32_t session_id);
void fp_session_foreach(void (*callback)(fp_session_t* session, void* user_data), void* user_data);
fp_error_t fp_session_set_user_data(uint32_t session_id, void* user_data);
void* fp_session_get_user_data(uint32_t session_id);

#ifdef __cplusplus
}
#endif

#endif
