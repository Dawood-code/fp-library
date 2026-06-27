// parser_fuzzer.cc — Fenir Protocol frame parser fuzzer
// Entry point: fp_parse_frame, fp_session_create, fp_protocol_process_frame
// Exercises: header parsing, TLV extraction, session lifecycle, protocol dispatch

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "fp.h"
#include "fp_session.h"
#include "fp_protocol.h"
#include "fp_packet.h"
#include "fp_packet.h"
#include "fp_fragment.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* Data, size_t Size) {
    if (Size < 8)
        return 0;

    static bool initialized = false;
    if (!initialized) {
        fp_init();
        initialized = true;
    }

    fp_parsed_frame_t frame;
    memset(&frame, 0, sizeof(frame));

    fp_error_t err = fp_parse_frame(Data, (uint32_t)Size, &frame);

    if (err == FP_OK) {
        uint32_t session_id;
        fp_session_create(&session_id);

        fp_protocol_context_t pctx;
        fp_protocol_init(&pctx, session_id);
        fp_protocol_process_frame(&pctx, Data, (uint32_t)Size);
        fp_protocol_shutdown(&pctx);

        uint32_t output_len = 8192;
        uint8_t* output = (uint8_t*)malloc(output_len);
        if (output) {
            fp_decode_payload(&frame, output, &output_len);
            free(output);
        }

        uint32_t tlv_count = 32;
        fp_tlv_parsed_t* tlvs = (fp_tlv_parsed_t*)malloc(
            tlv_count * sizeof(fp_tlv_parsed_t));
        if (tlvs) {
            fp_tlv_parse_chain(frame.raw_payload, frame.payload_len,
                                tlvs, &tlv_count);
            free(tlvs);
        }

        if (frame.header.frame_type == FP_FRAME_FRAGMENT &&
            frame.payload_len >= 12) {
            uint32_t msg_id = (uint32_t)frame.raw_payload[0] |
                              ((uint32_t)frame.raw_payload[1] << 8) |
                              ((uint32_t)frame.raw_payload[2] << 16) |
                              ((uint32_t)frame.raw_payload[3] << 24);
            uint32_t frag_id = (uint32_t)frame.raw_payload[4] |
                               ((uint32_t)frame.raw_payload[5] << 8) |
                               ((uint32_t)frame.raw_payload[6] << 16) |
                               ((uint32_t)frame.raw_payload[7] << 24);
            uint32_t frag_cnt = (uint32_t)frame.raw_payload[8] |
                                ((uint32_t)frame.raw_payload[9] << 8) |
                                ((uint32_t)frame.raw_payload[10] << 16) |
                                ((uint32_t)frame.raw_payload[11] << 24);
            uint32_t data_len = frame.payload_len - 12;

            if (frag_cnt > 0 && frag_cnt <= 64) {
                fp_fragment_submit(session_id, msg_id, frag_id, frag_cnt,
                                   frame.raw_payload + 12, data_len);

                uint8_t* reassembled = (uint8_t*)malloc(65536);
                if (reassembled) {
                    uint32_t reassembled_len = 65536;
                    fp_fragment_reassemble(session_id, msg_id,
                                            reassembled, &reassembled_len);
                    free(reassembled);
                }
            }
        }

        fp_session_destroy(session_id);
    }

    fp_free_parsed_frame(&frame);

    fp_fragment_collect_expired();
    fp_session_tick();

    return 0;
}
