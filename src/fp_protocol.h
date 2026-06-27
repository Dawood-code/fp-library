#ifndef FP_PROTOCOL_H
#define FP_PROTOCOL_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FP_PROTO_IDLE,
    FP_PROTO_AWAIT_HEADER,
    FP_PROTO_AWAIT_PAYLOAD,
    FP_PROTO_PROCESSING,
    FP_PROTO_AWAIT_ACK,
    FP_PROTO_ERROR
} fp_protocol_state_t;

typedef struct {
    fp_protocol_state_t state;
    uint32_t session_id;
    uint32_t current_sequence;
    uint32_t retry_count;
    uint32_t flags;
    fp_frame_header_t pending_header;
    uint8_t* pending_buffer;
    uint32_t pending_length;
    uint32_t pending_capacity;
    void* protocol_data;
} fp_protocol_context_t;

fp_error_t fp_protocol_init(fp_protocol_context_t* ctx, uint32_t session_id);
void fp_protocol_shutdown(fp_protocol_context_t* ctx);

fp_error_t fp_protocol_process_frame(fp_protocol_context_t* ctx,
                                      const uint8_t* data, uint32_t length);
fp_error_t fp_protocol_handle_version(fp_protocol_context_t* ctx,
                                       const fp_frame_header_t* header);
fp_error_t fp_protocol_handle_control(fp_protocol_context_t* ctx,
                                       const fp_parsed_frame_t* frame);
fp_error_t fp_protocol_handle_data(fp_protocol_context_t* ctx,
                                    const fp_parsed_frame_t* frame);
fp_error_t fp_protocol_handle_error(fp_protocol_context_t* ctx,
                                     const fp_parsed_frame_t* frame);

uint32_t fp_protocol_get_header_size(uint16_t version_major, uint16_t version_minor);
const char* fp_protocol_state_string(fp_protocol_state_t state);

bool fp_protocol_is_error(const fp_protocol_context_t* ctx);
bool fp_protocol_is_idle(const fp_protocol_context_t* ctx);
fp_error_t fp_protocol_reset(fp_protocol_context_t* ctx, uint32_t session_id);
uint32_t fp_protocol_pending_size(const fp_protocol_context_t* ctx);
fp_error_t fp_protocol_flush_pending(fp_protocol_context_t* ctx,
                                      uint8_t* output, uint32_t* output_len);

#ifdef __cplusplus
}
#endif

#endif
