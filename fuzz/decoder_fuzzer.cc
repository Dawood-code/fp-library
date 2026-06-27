// decoder_fuzzer.cc — Fenir Protocol decoder/transcoder fuzzer
// Entry point: fp_decode_payload, fp_decoder_escape_decode, fp_decode_stream
// Exercises: decoder table, escape sequences, compression, security context

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "fp.h"
#include "fp_decoder.h"
#include "fp_crypto.h"
#include "fp_compression.h"
#include "fp_security.h"
#include "fp_serialize.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* Data, size_t Size) {
    if (Size < 4)
        return 0;

    static bool initialized = false;
    if (!initialized) {
        fp_init();
        initialized = true;
    }

    uint32_t action = (uint32_t)Data[0] | ((uint32_t)Data[1] << 8);
    uint32_t offset = (action % (uint32_t)(Size - 2)) + 2;
    uint32_t data_len = (uint32_t)(Size - offset);

    const uint8_t* input = Data + offset;
    uint32_t input_len = data_len;

    uint32_t out_len = input_len * 4 + 4096;
    uint8_t* output = (uint8_t*)malloc(out_len);
    if (!output)
        return 0;

    switch (action % 8) {
    case 0: {
        fp_parsed_frame_t frame;
        memset(&frame, 0, sizeof(frame));
        if (fp_parse_frame(Data, (uint32_t)Size, &frame) == FP_OK) {
            uint32_t dec_len = out_len;
            fp_decode_payload(&frame, output, &dec_len);
            fp_free_parsed_frame(&frame);
        }
        break;
    }

    case 1: {
        fp_decoder_table_t table;
        fp_decoder_table_init(&table, action & 0x01);
        fp_decoder_table_load(&table, input, input_len);

        uint32_t escaped_len = out_len;
        fp_decoder_escape_decode(&table, input, input_len,
                                  output, &escaped_len);

        fp_decoder_table_free(&table);
        break;
    }

    case 2: {
        fp_decoder_state_t state;
        state.data = (uint8_t*)input;
        state.length = input_len;
        state.next_offset = 0;

        fp_decoder_table_t table;
        fp_decoder_table_init(&table, 1);

        uint32_t stream_len = out_len;
        fp_decode_stream(&state, &table, output, &stream_len);

        fp_decoder_table_free(&table);
        break;
    }

    case 3: {
        uint32_t bound = fp_compression_bound(input_len, FP_COMPRESS_CUSTOM);
        if (bound <= out_len) {
            fp_compression_decompress(input, input_len, output,
                                       &out_len, FP_COMPRESS_CUSTOM);
        }
        break;
    }

    case 4: {
        fp_crypto_context_t ctx;
        if (fp_security_init_context(&ctx, input, input_len % 32 + 1) == FP_OK) {
            uint32_t enc_len = out_len;
            fp_security_encrypt(&ctx, input, input_len, output, &enc_len);

            uint32_t dec_len = out_len;
            fp_security_decrypt(&ctx, output, enc_len, output, &dec_len);

            fp_crypto_free_context(&ctx);
        }
        break;
    }

    case 5: {
        uint32_t crc = fp_checksum_compute(input, input_len);
        fp_checksum_validate(NULL, input, input_len);
        (void)crc;
        break;
    }

    case 6: {
        fp_deserialize_state_t dstate;
        fp_deserialize_state_init(&dstate, input, input_len);

        fp_struct_layout_t layout;
        fp_field_descriptor_t fields[4];
        memset(fields, 0, sizeof(fields));
        fields[0].type = FP_FIELD_UINT32;
        fields[0].name = "field1";
        fields[1].type = FP_FIELD_UINT16;
        fields[1].name = "field2";
        fields[2].type = FP_FIELD_BYTES;
        fields[2].count = 8;
        fields[2].name = "field3";
        fields[3].type = FP_FIELD_FLAGS;
        fields[3].name = "flags";

        fp_serialize_layout_init(&layout, fields, 4);

        uint8_t struct_buf[128];
        memset(struct_buf, 0, sizeof(struct_buf));
        fp_deserialize_struct(&dstate, &layout, struct_buf);
        break;
    }

    case 7: {
        fp_security_init();

        fp_security_rotate_context();

        fp_crypto_context_t* ctx = fp_security_get_current();
        if (ctx) {
            uint32_t enc_len = out_len;
            fp_security_encrypt(ctx, input, input_len, output, &enc_len);
        }

        fp_security_rotate_context();
        fp_security_rotate_context();

        fp_security_shutdown();
        break;
    }
    }

    free(output);

    fp_async_dispatch();
    fp_fragment_collect_expired();
    fp_session_tick();

    return 0;
}
