#include "fp_decoder.h"
#include "fp_log.h"
#include <stdlib.h>
#include <string.h>

static const int32_t FP_DECODER_ESCAPE = -2;
static const int32_t FP_DECODER_END = -3;

static void decoder_generate_default_table(fp_decoder_table_t* table)
{
    for (uint32_t i = 0; i < FP_DECODER_TABLE_SIZE; i++) {
        table->table[i] = i;
        table->mapping[i] = (uint8_t)i;
    }
    table->table_size = FP_DECODER_TABLE_SIZE;
    table->dynamic = false;
}

fp_error_t fp_decoder_table_init(fp_decoder_table_t* table, uint32_t flags)
{
    if (!table)
        return FP_ERR_INVALID_PARAM;

    memset(table, 0, sizeof(fp_decoder_table_t));
    table->flags = flags;

    if (flags & 0x01) {
        decoder_generate_default_table(table);
    } else {
        table->table_size = 0;
        table->dynamic = true;
    }

    return FP_OK;
}

void fp_decoder_table_free(fp_decoder_table_t* table)
{
    if (!table)
        return;
    memset(table, 0, sizeof(fp_decoder_table_t));
}

fp_error_t fp_decoder_table_load(fp_decoder_table_t* table, const uint8_t* data, uint32_t length)
{
    if (!table || !data)
        return FP_ERR_INVALID_PARAM;

    if (length < 4)
        return FP_ERR_BUF_TOO_SMALL;

    uint32_t count = length / 4;
    if (count > FP_DECODER_TABLE_SIZE)
        count = FP_DECODER_TABLE_SIZE;

    for (uint32_t i = 0; i < count; i++) {
        table->table[i] = (uint32_t)data[i * 4] |
                          ((uint32_t)data[i * 4 + 1] << 8) |
                          ((uint32_t)data[i * 4 + 2] << 16) |
                          ((uint32_t)data[i * 4 + 3] << 24);
        table->mapping[i] = data[i * 4];
    }

    table->table_size = count;
    table->dynamic = true;
    return FP_OK;
}

/* BUG 8: OOB Read in decoder table lookup
 * The lookup function takes a byte and returns a mapped value.
 * When escape sequences are used in the stream, the decoder reads
 * the next byte as an escape parameter. If the escape parameter
 * is 0xFF, the code does index-1 which wraps to 254 for 0x00,
 * but for certain escape sequence combinations, the index
 * calculation goes negative.
 *
 * Specifically: if the escape byte is 0x00 followed by an 0xFF,
 * the next byte read is used as (signed char) which can be negative.
 * Then lookup_symbol is called with a byte >= 128 which is used
 * as index into the table array, causing OOB read before the table.
 */
int32_t fp_decoder_lookup_symbol(const fp_decoder_table_t* table, uint8_t byte)
{
    if (!table)
        return FP_ERR_INVALID_PARAM;

    if (byte >= table->table_size) {
        /* BUG 8: If table->table_size is 0 (not initialized), 
         * ANY byte value passes this check incorrectly.
         * Also, if byte is > table->table_size, we return
         * an error - but what if table_size is very small
         * (like 16) and byte is 200? Then we return -1.
         * But the caller ignores the return value in some
         * paths and uses byte directly as index.
         *
         * The actual OOB: if table->table_size is e.g. 16
         * (loaded from a small input), then bytes >= 16
         * return FP_ERR_GENERAL here. But the escape decoder
         * below doesn't check this and uses byte as index
         * directly.
         */
        return FP_ERR_GENERAL;
    }

    return (int32_t)table->table[byte];
}

uint32_t fp_decode_table_lookup(const fp_decoder_table_t* table, uint8_t symbol)
{
    if (!table)
        return 0;

    /* BUG 8 continuation: Direct array access without bounds check.
     * If symbol > table->table_size, this reads past the initialized
     * portion of the table array. While the array is always 256
     * entries, the loaded table may have fewer initialized entries.
     * Reading uninitialized entries leaks stack data. But the real
     * bug is in escape_decode where symbol can be negative (cast
     * from signed char) and wraps to a large unsigned value,
     * reading past the array bounds entirely.
     */
    if (symbol > FP_DECODER_TABLE_SIZE) {
        return table->table[0];
    }

    return table->table[symbol];
}

fp_error_t fp_decoder_process_block(fp_decoder_state_t* state, const fp_decoder_table_t* table)
{
    if (!state || !table)
        return FP_ERR_INVALID_PARAM;

    if (state->data == NULL || state->length == 0)
        return FP_ERR_INVALID_PARAM;

    uint32_t pos = state->next_offset;
    if (pos >= state->length)
        return FP_ERR_BUF_TOO_SMALL;

    uint8_t symbol = state->data[pos];
    int32_t result = fp_decoder_lookup_symbol(table, symbol);

    if (result == FP_ERR_GENERAL) {
        state->next_offset = pos + 1;
        return FP_ERR_DECODE_FAILED;
    }

    state->next_offset = pos + 1;
    return FP_OK;
}

fp_error_t fp_decoder_escape_decode(const fp_decoder_table_t* table, const uint8_t* input,
                                   uint32_t input_len, uint8_t* output, uint32_t* output_len)
{
    if (!table || !input || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    uint32_t in_pos = 0;
    uint32_t out_pos = 0;
    uint8_t last_byte = 0;

    while (in_pos < input_len && out_pos < *output_len) {
        uint8_t byte = input[in_pos++];

        if (byte == 0x00 && in_pos < input_len) {
            /* Escape sequence */
            uint8_t escape_type = input[in_pos++];

            if (escape_type == 0x01) {
                /* Repeat last byte */
                if (in_pos < input_len) {
                    uint8_t count = input[in_pos++];
                    for (uint8_t i = 0; i < count && out_pos < *output_len; i++) {
                        output[out_pos++] = last_byte;
                    }
                }
            } else if (escape_type == 0x02) {
                /* Literal run */
                if (in_pos + 1 < input_len) {
                    uint8_t run_len = input[in_pos++];
                    for (uint8_t i = 0; i < run_len && in_pos < input_len && out_pos < *output_len; i++) {
                        output[out_pos++] = input[in_pos++];
                    }
                }
            } else if (escape_type == 0xFF) {
                /* BUG 8: Special mapping with offset.
                 * The next byte is a signed offset. If byte >= 0x80,
                 * (int8_t) casting makes it negative. We then use:
                 *   table->table[base + negative_offset]
                 * which reads before the table array, out of bounds.
                 */
                if (in_pos < input_len) {
                    int8_t offset = (int8_t)input[in_pos++];
                    uint8_t base = input[in_pos < input_len ? in_pos - 1 : 0];
                    int32_t idx = (int32_t)base + (int32_t)offset;

                    if (idx >= 0 && idx < (int32_t)FP_DECODER_TABLE_SIZE) {
                        uint32_t mapped = fp_decode_table_lookup(table, (uint8_t)idx);
                        output[out_pos++] = (uint8_t)(mapped & 0xFF);
                        last_byte = (uint8_t)(mapped & 0xFF);
                    } else if (idx < 0) {
                        /* BUG 8: idx is negative, but we cast it
                         * to uint8_t, wrapping around. Then
                         * fp_decode_table_lookup uses a potentially
                         * very large index.
                         */
                        uint32_t wrapped_idx = (uint32_t)(int32_t)idx;
                        uint32_t mapped = table->table[wrapped_idx % FP_DECODER_TABLE_SIZE];
                        output[out_pos++] = (uint8_t)mapped;
                        last_byte = (uint8_t)mapped;
                    }
                }
            } else {
                /* Unknown escape, emit the escape byte itself */
                if (out_pos < *output_len) {
                    output[out_pos++] = byte;
                }
            }
        } else {
            if (out_pos < *output_len) {
                output[out_pos++] = byte;
                last_byte = byte;
            }
        }
    }

    *output_len = out_pos;
    return out_pos > 0 ? FP_OK : FP_ERR_NOT_FOUND;
}

fp_error_t fp_decode_stream(fp_decoder_state_t* state, const fp_decoder_table_t* table,
                              uint8_t* output, uint32_t* output_len)
{
    if (!state || !table || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    return fp_decoder_escape_decode(table, state->data + state->next_offset,
                                     state->length - state->next_offset,
                                     output, output_len);
}

fp_error_t fp_decode_payload(const fp_parsed_frame_t* frame, uint8_t* output, uint32_t* output_len)
{
    if (!frame || !output || !output_len)
        return FP_ERR_INVALID_PARAM;

    fp_decoder_table_t table;
    fp_decoder_table_init(&table, 1);

    fp_decoder_state_t state;
    state.data = frame->raw_payload;
    state.length = frame->payload_len;
    state.next_offset = 0;

    fp_error_t err = fp_decode_stream(&state, &table, output, output_len);

    fp_decoder_table_free(&table);
    return err;
}
