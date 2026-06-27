#ifndef FP_H
#define FP_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_init(void);
void fp_shutdown(void);

fp_error_t fp_parse_frame(const uint8_t* data, uint32_t length, fp_parsed_frame_t* frame);
void fp_free_parsed_frame(fp_parsed_frame_t* frame);

fp_error_t fp_decode_payload(const fp_parsed_frame_t* frame, uint8_t* output, uint32_t* output_len);

fp_error_t fp_session_create(uint32_t* session_id);
fp_error_t fp_session_destroy(uint32_t session_id);
fp_error_t fp_session_send(uint32_t session_id, const uint8_t* data, uint32_t length);
fp_error_t fp_session_receive(uint32_t session_id, uint8_t* buffer, uint32_t* length);
void fp_session_tick(void);

fp_error_t fp_stream_submit_chunk(uint32_t session_id, const fp_stream_chunk_t* chunk);
fp_error_t fp_stream_assemble(uint32_t session_id, uint32_t stream_id, uint8_t* output, uint32_t* output_len);

fp_error_t fp_fragment_submit(uint32_t session_id, uint32_t message_id, uint32_t fragment_id,
                               uint32_t fragment_count, const uint8_t* data, uint32_t length);
fp_error_t fp_fragment_reassemble(uint32_t session_id, uint32_t message_id,
                                   uint8_t* output, uint32_t* output_len);
void fp_fragment_collect_expired(void);

const fp_config_t* fp_config_get_active(void);
fp_error_t fp_config_load(const uint8_t* data, uint32_t length);
fp_error_t fp_config_reload(const uint8_t* data, uint32_t length);

fp_error_t fp_security_init_context(fp_crypto_context_t* ctx, const uint8_t* key, uint32_t key_len);
void fp_security_rotate_context(void);
fp_error_t fp_security_encrypt(fp_crypto_context_t* ctx, const uint8_t* in, uint32_t in_len,
                                uint8_t* out, uint32_t* out_len);
fp_error_t fp_security_decrypt(fp_crypto_context_t* ctx, const uint8_t* in, uint32_t in_len,
                                uint8_t* out, uint32_t* out_len);

fp_error_t fp_compression_decompress(const uint8_t* input, uint32_t input_len,
                                      uint8_t* output, uint32_t* output_len,
                                      fp_compression_algo_t algo);

uint32_t fp_checksum_compute(const uint8_t* data, uint32_t length);
bool fp_checksum_validate(const fp_frame_header_t* header, const uint8_t* payload, uint32_t payload_len);

void fp_log_write_fmt(int level, const char* format, ...);

fp_error_t fp_async_submit(fp_async_callback_t callback, void* context, uint32_t delay_ms);
void fp_async_dispatch(void);
void fp_async_process_queue(void);
uint32_t fp_async_pending_count(void);

uint32_t fp_decode_table_lookup(const fp_decoder_table_t* table, uint8_t symbol);
fp_error_t fp_decode_stream(fp_decoder_state_t* state, const fp_decoder_table_t* table,
                             uint8_t* output, uint32_t* output_len);

bool fp_tlv_parse_chain(const uint8_t* data, uint32_t length,
                         fp_tlv_parsed_t* results, uint32_t* count);

fp_error_t fp_payload_process(fp_payload_group_t* group, uint32_t index);
void fp_payload_cleanup(fp_payload_group_t* group);

#ifdef __cplusplus
}
#endif

#endif
