#ifndef CORK_DECODER_H
#define CORK_DECODER_H

#include "cork/types.h"
#include "cork/reader.h"
#include "cork/buffer.h"
#include "cork/message.h"
#include "cork/schema.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct cork_decoder_state {
    const cork_schema *schema;
    uint32_t remaining;
    uint32_t depth;
    uint32_t nesting_budget;
    uint32_t field_count;
    cork_message *output;
    cork_buffer *pool;
} cork_decoder_state;

cork_status cork_decoder_decode(cork_reader *rd, const cork_schema *schema, cork_message *output, cork_buffer *pool);
cork_status cork_decoder_decode_field(cork_reader *rd, cork_decoder_state *state);
cork_status cork_decoder_decode_message_header(cork_reader *rd, uint32_t *message_size);
cork_status cork_decoder_decode_length_delimited(cork_reader *rd, cork_decoder_state *state, uint32_t field_number);
cork_status cork_decoder_decode_nested(cork_reader *rd, cork_decoder_state *state, uint32_t field_number);
cork_status cork_decoder_decode_primitive(cork_reader *rd, cork_decoder_state *state, uint32_t field_number, uint32_t wire_type);
cork_status cork_decoder_decode_resource_ref(cork_reader *rd, cork_decoder_state *state, uint32_t field_number);

cork_status cork_decoder_decode_packed(cork_reader *rd, cork_decoder_state *state, uint32_t field_number, uint32_t wire_type);
cork_status cork_decoder_skip_unknown(cork_reader *rd, cork_decoder_state *state, uint32_t wire_type);
cork_status cork_decoder_decode_map_entry(cork_reader *rd, cork_decoder_state *state, uint32_t field_number);
cork_status cork_decoder_decode_oneof(cork_reader *rd, cork_decoder_state *state, uint32_t field_number);
cork_status cork_decoder_decode_enum(cork_reader *rd, cork_decoder_state *state, uint32_t field_number);
uint32_t cork_decoder_state_depth(const cork_decoder_state *state);
uint32_t cork_decoder_state_remaining(const cork_decoder_state *state);
bool cork_decoder_state_is_finished(const cork_decoder_state *state);
cork_status cork_decoder_state_reset(cork_decoder_state *state, const cork_schema *schema, cork_message *output, cork_buffer *pool);

#ifdef __cplusplus
}
#endif

#endif



/* end of decoder.h */


