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

#ifdef __cplusplus
}
#endif

#endif
