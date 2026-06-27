#ifndef FP_STREAM_H
#define FP_STREAM_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_stream_init(void);
void fp_stream_shutdown(void);

fp_error_t fp_stream_chunk_create(uint32_t chunk_id, uint32_t seq_start, uint32_t seq_end,
                                    const uint8_t* data, uint32_t length,
                                    fp_stream_chunk_t** chunk_out);
void fp_stream_chunk_free(fp_stream_chunk_t* chunk);

fp_error_t fp_stream_insert_chunk(uint32_t session_id, fp_stream_chunk_t* chunk);
fp_error_t fp_stream_merge_chunks(fp_stream_chunk_t* base, const fp_stream_chunk_t* other);
fp_stream_chunk_t* fp_stream_find_chunk(uint32_t session_id, uint32_t sequence);
void fp_stream_purge_session(uint32_t session_id);

uint32_t fp_stream_count_chunks(uint32_t session_id);
uint32_t fp_stream_total_chunks(void);
uint32_t fp_stream_count_sessions(void);
void fp_stream_defragment(fp_stream_chunk_t* chunk);
uint32_t fp_stream_available_data(uint32_t session_id);
bool fp_stream_has_gaps(uint32_t session_id, uint32_t stream_id);

#ifdef __cplusplus
}
#endif

#endif
