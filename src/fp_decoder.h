#ifndef FP_DECODER_H
#define FP_DECODER_H

#include "fp_types.h"

#ifdef __cplusplus
extern "C" {
#endif

fp_error_t fp_decoder_table_init(fp_decoder_table_t* table, uint32_t flags);
void fp_decoder_table_free(fp_decoder_table_t* table);
fp_error_t fp_decoder_table_load(fp_decoder_table_t* table, const uint8_t* data, uint32_t length);

int32_t fp_decoder_lookup_symbol(const fp_decoder_table_t* table, uint8_t byte);
fp_error_t fp_decoder_process_block(fp_decoder_state_t* state, const fp_decoder_table_t* table);

fp_error_t fp_decoder_escape_decode(const fp_decoder_table_t* table, const uint8_t* input,
                                     uint32_t input_len, uint8_t* output, uint32_t* output_len);

#ifdef __cplusplus
}
#endif

#endif
